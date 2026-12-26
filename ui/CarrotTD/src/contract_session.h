#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QProcess>
#include <QFile>
#include <QUuid>
#include <QCoreApplication>
#include <QSet>

class ContractSession : public QObject {
    InterfaceWindow& ui;
    QProcess process;
    QTimer deadline;
    QByteArray buffer;
    enum Phase { Idle, Hello, MapPending, ConfigPending, FramePending, Playing, Ended, Closing, Failed } phase=Idle;
    QHash<QString,QVector<int>> costs;
    int requestedLevel=1;
    qint64 latestTick=-1;
    QString engineRoot;
    QFile rawLog;
    QString logFolder;
    bool closingWindow=false,receivedBye=false,closeTimedOut=false,closeTerminated=false;
    void write(QJsonObject object) {
        process.write(QJsonDocument(object).toJson(QJsonDocument::Compact)+"\n");
    }
    void fail(QString reason) {
        if(phase==Failed || phase==Closing)return;
        phase=Failed;deadline.stop();process.kill();
        ui.pages->setCurrentIndex(1);ui.engineExited();ui.notice->setText(reason);
    }
    static QPointF point(QJsonArray a,int i=0) {return {a.at(i).toDouble(),a.at(i+1).toDouble()};}
    static QString reason(const QJsonObject& o){
        const QString code=o["code"].toString();
        QString detail=o["msg"].toString(o["message"].toString());
        if(detail.isEmpty()){
            static const QHash<QString,QString> descriptions={
                {"occupied","该格已被占用"},{"blocked","该格不可建塔"},
                {"not_implemented","引擎功能尚未实现"},
                {"bad_command","指令无效"},{"config_error","引擎配置错误"}
            };
            detail=descriptions.value(code,"引擎提示");
        }
        if(!code.isEmpty())detail+=QString(" [%1]").arg(code);
        auto cell=o["cell"].toArray();
        if(cell.size()==2)detail+=QString("（格子 %1, %2）").arg(cell[0].toInt()).arg(cell[1].toInt());
        return detail;
    }
    void handle(QJsonObject o) {
        const auto type=o["type"].toString();
        if(phase==Closing){if(type=="BYE")receivedBye=true;return;}
        if(phase==Failed)return;
        if(type=="engine_error" || (type=="info" && phase!=Playing)) {
            fail(reason(o));return;
        }
        if(phase==Hello && type=="HELLO_ACK") {
            if(o["protocol_version"].toInt()!=1){fail("协议版本不匹配");return;}
            deadline.stop();startGame();return;
        }
        if(phase==MapPending && type=="map") {
            Map m;auto grid=o["grid"].toObject();
            m.columns=grid["width"].toInt();m.rows=grid["height"].toInt();
            m.goal=point(o["end"].toArray());
            const auto routeData=o["routes"].toArray();
            if(routeData.isEmpty()){
                QVector<QPointF> path;
                for(auto v:o["path"].toArray())path.append(point(v.toArray()));
                m.paths={path};
                m.spawns={point(o["start"].toArray())};
            }else{
                QVector<QPair<QPointF,QPointF>> portals;
                for(auto route:routeData){
                    QVector<QPointF> previousLeg;
                    for(auto v:route.toObject()["legs"].toArray()){
                        QVector<QPointF> leg;
                        for(auto cell:v.toArray())leg.append(point(cell.toArray()));
                        if(leg.isEmpty())continue;
                        if(previousLeg.isEmpty()){
                            if(!m.spawns.contains(leg.first()))m.spawns.append(leg.first());
                        }else{
                            const auto pair=qMakePair(previousLeg.last(),leg.first());
                            if(!portals.contains(pair))portals.append(pair);
                        }
                        m.paths.append(leg);
                        previousLeg=leg;
                    }
                }
                for(int pair=0;pair<portals.size();++pair){
                    m.portals.append({portals[pair].first,pair,false});
                    m.portals.append({portals[pair].second,pair,true});
                }
            }
            QSet<QPoint> blocked;
            for(auto cell:o["blocked"].toArray())blocked.insert(point(cell.toArray()).toPoint());
            for(int y=0;y<m.rows;++y)for(int x=0;x<m.columns;++x) {
                const QPoint cell{x,y};
                bool reserved=blocked.contains(cell);
                for(const auto& path:m.paths)
                    for(int i=1;i<path.size();++i)
                        reserved|=QRect(path[i-1].toPoint(),path[i].toPoint()).normalized().contains(cell);
                if(!reserved)m.buildable.append(cell);
            }
            ui.scene->selected.reset();ui.receiveMap(m);phase=ConfigPending;return;
        }
        if(phase==ConfigPending && type=="config") {
            costs.clear();
            QJsonArray definitions;
            if(!engineRoot.isEmpty()){
                QFile file(QDir(engineRoot).filePath("engine/config/tower.json"));
                if(file.open(QIODevice::ReadOnly))definitions=QJsonDocument::fromJson(file.readAll()).array();
            }
            QVector<TowerType> towers;
            for(auto v:o["towers"].toArray()){
                auto t=v.toObject();
                QString key=t["type"].toString();
                QVector<int> prices{t["cost"].toInt()};
                if(engineRoot.isEmpty() && (key=="arrow" || key=="slow" || key=="bomb")){
                    prices.append(key=="arrow"?50:key=="slow"?50:70);
                    prices.append(key=="arrow"?80:key=="slow"?80:100);
                }else for(auto entry:definitions){
                    auto def=entry.toObject();if(def["type"].toString()!=key)continue;
                    for(auto l:def["levels"].toArray()){
                        int cost=l.toObject()["upgrade_cost"].toInt();if(cost>0)prices.append(cost);
                    }
                }
                costs.insert(key,prices);
                towers.append({t["type"].toString(),t["name"].toString(),t["icon"].toString(),t["cost"].toInt()});
            }
            QHash<QString,EnemyType> enemies;
            for(auto v:o["enemies"].toArray()){
                auto e=v.toObject();enemies.insert(e["type"].toString(),{e["name"].toString(),e["icon"].toString()});
            }
            ui.receiveConfig(towers,enemies);phase=FramePending;return;
        }
        if((phase==FramePending || phase==Playing) && type=="state") {
            const qint64 tick=o["tick"].toInteger(-1);
            if(tick<0 || tick<latestTick)return;
            latestTick=tick;
            Frame f;f.continuousCoordinates=true;f.gold=o["gold"].toInt();f.health=o["hp"].toInt();f.wave=o["wave"].toInt();
            const int totalWaves=o["total_waves"].toInt(0);
            if(totalWaves>0)f.totalWaves=totalWaves;
            f.speed=o["speed"].toInt();f.paused=o["paused"].toBool();f.canNextWave=f.wave<f.totalWaves;
            for(auto v:o["towers"].toArray()){
                auto a=v.toArray();Tower tower{QString::number(a.at(0).toInt()),a.at(1).toString(),point(a,2).toPoint(),a.at(4).toInt()};
                auto prices=costs.value(tower.type);tower.upgradeCost=prices.value(tower.level,-1);
                int spent=0;for(int i=0;i<tower.level && i<prices.size();++i)spent+=prices[i];
                tower.refund=tower.level<=prices.size()?spent*3/5:-1;
                f.towers.append(tower);
            }
            for(auto v:o["enemies"].toArray()){
                auto a=v.toArray();f.enemies.append({QString::number(a.at(0).toInt()),a.at(1)=="runner"?MonsterKind::Runner:MonsterKind::Normal,point(a,2),a.at(4).toDouble(),a.at(5).toDouble(),a.at(1).toString()});
            }
            for(auto v:o["bullets"].toArray())f.bullets.append({point(v.toArray(),1)});
            if(o.contains("focus")) {
                const auto focus=o["focus"].toObject();
                if(o["focus"].isObject() && focus["id"].toInt()>0)
                    f.focus=FocusTarget{focus["kind"].toString(),focus["id"].toInt()};
            }
            for(auto v:o["obstacles"].toArray()) {
                auto a=v.toObject();Obstacle obstacle;
                obstacle.id=QString::number(a["id"].toInt());
                auto cell=a["cell"].toArray(),size=a["size"].toArray();
                if(cell.size()==2)obstacle.cell={cell[0].toInt(),cell[1].toInt()};
                if(size.size()==2)obstacle.span={size[0].toInt(),size[1].toInt()};
                const QString kind=a["kind"].toString();
                obstacle.kind=kind=="tree"?ObstacleKind::Tree:kind=="fence"?ObstacleKind::Fence
                    :kind=="well"?ObstacleKind::Well:kind=="large_rock"?ObstacleKind::LargeRock
                    :ObstacleKind::SmallRock;
                obstacle.health=a["hp"].toDouble();obstacle.maxHealth=a["max_hp"].toDouble();
                f.obstacles.append(obstacle);
            }
            ui.receiveFrame(f);
            if(phase==FramePending){deadline.stop();ui.gameStarted();ui.notice->setText("点击空地建塔；点击路边的石头、树、栅栏、水井集火打掉，可得金币并腾出格子。");phase=Playing;}
        } else if(phase==Playing && type=="result"){
            phase=Ended;ui.receiveEvent({EventKind::Result,{},o["win"].toBool()});
            ui.resultSummary->setText(QString("击杀 %1　漏怪 %2　剩余金币 %3　生命 %4　耗时 %5 tick").arg(o["kills"].toInt()).arg(o["leaks"].toInt()).arg(o["gold_left"].toInt()).arg(o["hp_left"].toInt()).arg(o["duration_ticks"].toInt()));
        } else if(phase==Playing){
            Event event;
            const QString key=o["enemy_type"].toString();
            const QString name=ui.scene->enemyTypes.value(key).name;
            const QString enemy=name.isEmpty()?key:name;
            if(type=="kill"){
                event.kind=EventKind::Kill;
                event.message=QString("击败%1，获得 %2 金币").arg(enemy).arg(o["gold"].toInt());
            }else if(type=="leak"){
                event.kind=EventKind::Leak;
                event.message=QString("%1抵达终点，损失 %2 生命").arg(enemy).arg(o["hp_damage"].toInt());
            }else if(type=="wave"){
                event.kind=EventKind::Wave;
                event.message=QString("第 %1 / %2 波开始").arg(o["wave"].toInt()).arg(o["total"].toInt());
            }else if(type=="gold"){
                const int delta=o["delta"].toInt();
                event.message=QString("金币变化 %1%2，本次结余 %3").arg(delta>0?"+":"").arg(delta).arg(o["total"].toInt());
            }else if(type=="obstacle_destroyed"){
                const QString kind=o["kind"].toString();
                const QString label=kind=="tree"?QStringLiteral("小树"):kind=="fence"?QStringLiteral("栅栏")
                    :kind=="well"?QStringLiteral("水井"):QStringLiteral("石头");
                event.message=QString("击破了%1，获得 %2 金币").arg(label).arg(o["gold"].toInt());
            }else if(type=="info")event.message=reason(o);
            else return;
            ui.receiveEvent(event);
        }
    }
    void startGame(){ui.resetContractGame();latestTick=-1;phase=MapPending;deadline.start(5000);write({{"type","start"},{"level_id",requestedLevel}});}
    void command(const Command& c){
        if(c.action==Action::Start){
            requestedLevel=c.level;
            if(phase==Ended){startGame();return;}
            if(process.state()!=QProcess::NotRunning)return;
            phase=Hello;buffer.clear();
            rawLog.close();
            logFolder=QCoreApplication::applicationDirPath()+"/logs/"+QUuid::createUuid().toString(QUuid::WithoutBraces);
            rawLog.setFileName(logFolder+"/received.jsonl");
            if(!QDir().mkpath(logFolder) || !rawLog.open(QIODevice::WriteOnly)){
                fail("无法创建联调日志："+logFolder);return;
            }
            process.setWorkingDirectory(engineRoot.isEmpty()?QCoreApplication::applicationDirPath():engineRoot);
            QStringList args={"-X","utf8","-u"};
            if(engineRoot.isEmpty())args<<"contract_mock.py";else args<<"-m"<<"engine.main"<<"--stdio"<<"--log"<<logFolder+"/engine.log";
            process.start("python",args);deadline.start(2000);return;
        }
        if(c.action==Action::Quit){
            if(process.state()!=QProcess::NotRunning){phase=Closing;receivedBye=false;closeTimedOut=false;closeTerminated=false;write({{"type","exit"}});deadline.start(1500);}
            return;
        }
        if(phase!=Playing)return;
        QJsonObject o;
        switch(c.action){
        case Action::Build:o={{"type","place_tower"},{"tower_type",c.towerType},{"cell",QJsonArray{c.cell.x(),c.cell.y()}}};break;
        case Action::Upgrade:case Action::Sell:o={{"type",c.action==Action::Sell?"sell_tower":"upgrade_tower"},{"tower_id",c.towerId.toInt()}};break;
        case Action::NextWave:o={{"type","next_wave"},{"wave_index",c.wave}};break;
        case Action::Speed:o={{"type","set_speed"},{"value",int(c.speed)}};break;
        case Action::Pause:case Action::Resume:o={{"type",c.action==Action::Pause?"pause":"resume"}};break;
        case Action::FocusFire:o={{"type","toggle_focus"},{"target_kind",c.targetKind},{"target_id",c.targetId}};break;
        default:return;
        }
        write(o);
    }
public:
    ContractSession(InterfaceWindow& window,QString root):ui(window),engineRoot(root){
        ui.onCommand=[this](const Command& c){command(c);};
        ui.closePending=[this]{closingWindow=process.state()!=QProcess::NotRunning;return closingWindow;};
        process.setProcessChannelMode(QProcess::SeparateChannels);
        deadline.setSingleShot(true);
        connect(&deadline,&QTimer::timeout,this,[this]{
            if(phase==Closing){
                if(!closeTerminated){closeTerminated=true;process.terminate();deadline.start(1000);}
                else{closeTimedOut=true;process.kill();}
            } else fail("等待引擎响应超时");
        });
        connect(&process,&QProcess::started,this,[this]{write({{"type","HELLO"}});});
        connect(&process,&QProcess::readyReadStandardError,this,[this]{qWarning().noquote()<<process.readAllStandardError();});
        connect(&process,&QProcess::readyReadStandardOutput,this,[this]{
            const auto chunk=process.readAllStandardOutput();
            if(rawLog.write(chunk)!=chunk.size() || !rawLog.flush()){fail("联调收包日志写入失败");return;}
            buffer+=chunk;qsizetype n;
            while((n=buffer.indexOf('\n'))>=0){
                if(n>65536){fail("引擎报文过长");return;}
                auto doc=QJsonDocument::fromJson(buffer.left(n));buffer.remove(0,n+1);
                if(!doc.isObject()){fail("引擎 JSON 格式错误");return;}handle(doc.object());
            }
            if(buffer.size()>65536)fail("引擎报文过长");
        });
        connect(&process,&QProcess::errorOccurred,this,[this](QProcess::ProcessError){fail(process.errorString());});
        connect(&process,&QProcess::finished,this,[this](int code,QProcess::ExitStatus status){
            if(phase==Closing){deadline.stop();phase=Idle;
                if(receivedBye && !closeTimedOut && status==QProcess::NormalExit && code==0){
                    if(closingWindow)ui.close();
                }else{
                    closingWindow=false;
                    fail(QString("引擎关闭异常：%1，退出码 %2").arg(closeTimedOut?"等待退出超时":receivedBye?"进程异常退出":"未收到 BYE").arg(code));
                }}
            else fail(QString("引擎退出，退出码 %1").arg(code));
        });
    }
};
