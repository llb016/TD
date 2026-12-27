#pragma once
// The campaign uses the same command and frame interface as the packaged session.
class Campaign {
    using K=MonsterKind;
    using Route=QVector<QVector<QPointF>>;
    InterfaceWindow& ui;
    Frame frame;
    Map map;
    Level garden;
    QVector<QVector<QPainterPath>> paths;
    void addRoute(Route route){
        QVector<QPainterPath> legs;
        for(auto points:route){map.paths<<points;legs<<roundedRoute(points);}
        paths<<legs;
    }
    #include "maps.inl"
    #include "cloud_map.inl"
    struct Projectile{
        QString type;
        QPointF pos,velocity;
        int target;
        double damage,remaining;
        int jumps;
        QSet<int> pierced;
        double elapsed=0,duration=0;
        QPointF launch,landing;
    };
    QVector<Projectile> shots;
    QTimer timer;
    QElapsedTimer elapsed;
    struct Curtain: QWidget {
        double opacity=0;
        QString title,bonus;
        explicit Curtain(QWidget* host):QWidget(host){hide();}
        void paintEvent(QPaintEvent*) override{
            QPainter painter(this);
            painter.setOpacity(opacity);painter.fillRect(rect(),Qt::white);
            if(opacity>.75){
                painter.setOpacity(4*opacity-3);
                Art::label(painter,QRectF(0,height()*.5-64,width(),70),title,38,QColor("#734320"),800);
                Art::label(painter,QRectF(0,height()*.5+16,width(),50),bonus,21,QColor("#297059"),600);
            }
        }
    };
    Curtain* curtain;
    QVariantAnimation fade;
    bool changing=false;
    int attackBonus=0,hasteBonus=0,goldBonus=0,heartBonus=0,lootBonus=0,waveBonus=0;
    QVector<int> offered;
    const QStringList perks{"重型弹头","连发装置","储备金","坚固护盾","赏金猎手","后勤补给"};
    const QStringList benefit{"炮台伤害 +15%","攻击速度 +15%","开局金币 +150","获得 3 点护盾","每次击杀 +4 金币","波间奖励 +45 金币"};
    void offer(){
        offered.clear();
        while(offered.size()<3){
            int index=randomSource()->bounded(int(perks.size()));
            if(!offered.contains(index))offered<<index;
        }
        for(int i=0;i<3;i++){
            const int k=offered[i];
            ui.bonusPage->cards[i]->configure(k,perks[k],benefit[k]);
        }
        ui.bonusPage->setup(ui.kit,runName(level+1),QString("%1  已通关      ·      生命 %2 / %3%4      ·      下一关  %5")
            .arg(runName(level)).arg(frame.health).arg(frame.maxHealth)
            .arg(frame.shield?QString("    护盾 %1").arg(frame.shield):QString()).arg(runName(level+1)));
        ui.pages->setCurrentWidget(ui.bonusPage);
    }
    void choose(int index){
        if(changing || ui.pages->currentWidget()!=ui.bonusPage || index<0 || index>=offered.size())return;
        changing=true;
        ui.kit=ui.bonusPage->loadout();
        int next=level+1,perk=offered[index];
        if(perk==3)frame.shield+=3;
        int* values[]={&attackBonus,&hasteBonus,&goldBonus,&heartBonus,&lootBonus,&waveBonus};
        ++*values[perk];
        curtain->title=QString("第 %1 关   ·   %2").arg(next).arg(runName(next));
        curtain->bonus=perks[perk]+"    "+benefit[perk];
        curtain->setGeometry(ui.rect());curtain->show();curtain->raise();
        ui.pages->setEnabled(false);
        fade.start();
    }
    bool testing=false,playing=false;
    int level=1,serial=0,spawned=0,count=0;
    Frame checkpoint;
    bool hasCheckpoint=false;
    QRandomGenerator testRandom{20261226};
    QRandomGenerator* randomSource(){return testing?&testRandom:QRandomGenerator::global();}
    double nextSpawn=0;
    static double dist(QPointF a,QPointF b){return QLineF(a,b).length();}
    static QPointF center(const Obstacle& o){return o.cell+QPointF(.5,.5)*(o.size-1);}
    void fx(QPointF a,QString type,double radius=0,double life=.32){
        frame.effects.append({a,a,type,0,life,radius});
    }
    // Snapshot at the start of each wave so a defeat can resume from that node.
    void saveCheckpoint(){
        checkpoint=frame;
        checkpoint.enemies.clear();
        checkpoint.missiles.clear();
        checkpoint.effects.clear();
        checkpoint.focus.reset();
        checkpoint.boss=BossState{};
        checkpoint.paused=false;
        checkpoint.health=qMax(checkpoint.health,6);
        hasCheckpoint=true;
    }
    void retryCheckpoint(){
        if(!hasCheckpoint || changing || !ui.campaign)return;
        frame=checkpoint;
        frame.canNextWave=false;frame.countdown=0;
        frame.enemies.clear();frame.missiles.clear();frame.effects.clear();
        frame.boss=BossState{};frame.focus.reset();
        shots.clear();
        spawned=0;count=9+level+frame.wave*3;nextSpawn=0;
        playing=true;elapsed.restart();
        ui.receiveMap(map);ui.receiveConfig(ui.kit);ui.receiveFrame(frame);
        ui.gameStarted();ui.presentLatest();
        ui.receiveEvent({EventKind::Notice,QStringLiteral("从第 %1 波重新开始 · 生命 %2").arg(qMax(1,frame.wave)).arg(frame.health)});
    }
    void jumpTo(int n){
        if(n<1 || n>4 || changing || !ui.campaign)return;
        frame.health=10;
        frame.shield=n==1?0:(playing?frame.shield:0);
        if(n==1)attackBonus=hasteBonus=goldBonus=heartBonus=lootBonus=waveBonus=0;
        begin(n);
        ui.receiveEvent({EventKind::Notice,QStringLiteral("指令跳关 · 第 %1 关「%2」").arg(n).arg(runName(n))});
    }
    void begin(int n){
        if(n<1||n>4||ui.kit.isEmpty()||ui.kit.size()>3)return;
        if(n==1)attackBonus=hasteBonus=goldBonus=heartBonus=lootBonus=waveBonus=0;
        const int carriedHP=n==1?10:frame.health;
        const int carriedShield=n==1?0:frame.shield;
        ui.stage(n);
        level=n;frame=Frame{};map=Map{};shots.clear();paths.clear();
        serial=spawned=count=0;nextSpawn=0;
        if(n==2){
            loadOriginalMap();
            QTransform toGrid(1./58,0,0,1./58,-118./58,-158./58);
            for(auto& route:garden.routes){
                QVector<QPainterPath> legs;
                for(auto& part:route.parts)legs<<toGrid.map(part);
                paths<<legs;
            }
        }else if(n==3)loadPlatformMap();
        else if(n==4)loadCloudMap();
        else loadReturnMap();
        frame.enemies.clear();
        for(auto& o:frame.obstacles)o.id=QString::number(++serial);
        frame.gold=(n==3?700:n==4?640:470)+150*goldBonus;
        frame.health=carriedHP;frame.maxHealth=10;frame.shield=carriedShield;
        frame.wave=0;frame.countdown=5;frame.totalWaves=4+n;
        ui.receiveMap(map);ui.receiveConfig(ui.kit);ui.receiveFrame(frame);
        ui.gameStarted();ui.presentLatest();
        playing=true;elapsed.restart();
        saveCheckpoint();
    }
    // Each map starts with a fresh defense. Ramp up faster once towers are upgraded.
    int waveSteps()const{return qMax(0,frame.wave-1);}
    double healthScale()const{
        const int n=waveSteps();
        return .76+.13*(level-1)+.18*n+.004*n*n;
    }
    double movementRate()const{return 1.48+.01*(level-1)+.03*waveSteps();}
    double spawnInterval()const{return qMax(.38,.835-.065*waveSteps());}
    bool rushWave()const{return frame.wave>=3 && frame.wave%2 && frame.wave<frame.totalWaves;}
    void spawn(){
        const int i=spawned++,w=frame.wave;
        K k=K::Normal;
        if(w==frame.totalWaves && i==count-1)k=K::Boss;
        else if(rushWave() && i%12<3)k=i%12==0?K::Tank:K::Runner;
        else if(w>=4 && i%6==2)k=K::Splitter;
        else if(w>=3 && i%5==3)k=K::Tank;
        else if(w>=2 && i%5==1)k=K::Frost;
        else if(i%3==2)k=K::Runner;
        int route=map.platforms?((i+w)%4)*2+((i/4+w)%2):(i+w)%2;
        if(map.cloud){
            int lane=i%2;
            route=lane*2+int((w%2==1)==(lane==0));
        }
        if(rushWave() && i%12<3){
            // Keep each trio on one route, alternating lanes between groups.
            int lane=(i/12+w/2)%2;
            route=map.cloud?lane*2+int(lane==0):map.platforms?(i/12+w)%4*2+lane:lane;
        }
        double hp=monsterSpec(k).health*healthScale();
        if(k==K::Boss)hp*=1.16;
        Enemy e{QString::number(++serial),k,paths[route][0].pointAtPercent(0),hp,hp};
        if(k==K::Boss){
            frame.boss.stage=level;frame.boss.id=serial;frame.boss.entry=1.6;
            fx(e.position,"arrival",1,.85);
        }
        e.route=route;e.stride=serial*1.73;frame.enemies<<e;
    }
    void move(Enemy& e,double dt){
        e.slow=qMax(0.,e.slow-dt);e.hurt=qMax(0.,e.hurt-dt);
        if(e.kind==K::Boss && frame.boss.stun>0)return;
        if(e.warp>0){e.warp=qMax(0.,e.warp-dt);return;}
        double step=dt*movementRate()*monsterSpec(e.kind).speedFactor*(e.slow>0?.52:1);
        if(map.springGarden && e.route<2){
            auto fork=garden.routes[e.route].forks[e.leg];
            if(e.distance<fork.distance/58 && e.distance+step>=fork.distance/58 && frame.gatesOpen[fork.barrier])
                e.route=fork.branch;
        }
        e.distance+=step;e.progress+=step;
        auto& legs=paths[e.route];auto& path=legs[e.leg];
        if(e.distance>=path.length()){
            if(e.leg+1==legs.size()){
                int loss=e.kind==K::Boss?6:e.kind==K::Tank?2:1;
                const int blocked=qMin(frame.shield,loss);
                frame.shield-=blocked;
                frame.health=qMax(0,frame.health-loss+blocked);
                e.health=-1;fx(map.goal,"hit",.8);return;
            }
            const QString color=(map.springGarden?e.route%2:map.platforms?e.route/4:0)?"violet":"aqua";
            fx(path.pointAtPercent(1),color,1.05,.48);
            e.position=legs[++e.leg].pointAtPercent(0);e.distance=0;e.warp=.32;
            fx(e.position,color,1.1,.55);return;
        }
        auto pos=path.pointAtPercent(path.percentAtLength(e.distance));
        if(qAbs(pos.x()-e.position.x())>.0001)e.left=pos.x()<e.position.x();
        double tilt=(pos.x()-e.position.x())/qMax(step,.00001);
        e.lean+=(tilt-e.lean)*qMin(1.,dt*10);
        e.stride+=step*6.2;
        e.position=pos;
    }
    Enemy* find(int id){
        for(auto& e:frame.enemies)if(e.id.toInt()==id && e.health>0)return &e;
        return nullptr;
    }
    Obstacle* rock(int id){
        for(auto& o:frame.obstacles)if(o.id.toInt()==id && o.health>0)return &o;
        return nullptr;
    }
    #include "boss_logic.inl"
    void hit(Enemy& e,double power,bool chill=false){
        if(e.health<=0)return;
        if(e.kind==K::Boss)bossDamage(e,power);
        e.health-=power;e.hurt=.16;if(chill)e.slow=1.6;
        if(e.kind==K::Boss)startCast(e);
        fx(e.position,chill?"aqua":"hit",.36,.2);
    }
    void reap(){
        QVector<Enemy> kids;
        for(int i=frame.enemies.size()-1;i>=0;--i){
            auto e=frame.enemies[i];if(e.health>0)continue;
            frame.enemies.removeAt(i);
            if(e.distance>=paths[e.route][e.leg].length())continue;
            if(e.kind==K::Boss){
                frame.boss.cast=0;frame.boss.death=.9;
                fx(e.position,"defeat",1,.9);
            }
            if(!e.summoned)frame.gold+=(e.kind==K::Mini?4:e.kind==K::Tank?20:12)+4*lootBonus;
            fx(e.position,"burst",.72,.34);
            if(e.kind==K::Frost){
                fx(e.position,"aqua",2.65,.6);
                for(auto& t:frame.towers)if(dist(t.cell,e.position)<=2.65)t.frost=3.5;
            }else if(e.kind==K::Splitter){
                for(int j=0;j<2;++j){
                    Enemy child=e;child.kind=K::Mini;child.id=QString::number(++serial);
                    child.health=child.maxHealth=e.maxHealth*.27;child.hurt=0;
                    child.distance=qMax(0.,e.distance-j*.48);child.progress-=j*.48;
                    auto& path=paths[e.route][e.leg];
                    child.position=path.pointAtPercent(path.percentAtLength(child.distance));
                    kids<<child;
                }
            }
        }
        frame.enemies+=kids;
        for(int i=frame.obstacles.size()-1;i>=0;--i)if(frame.obstacles[i].health<=0){
            fx(center(frame.obstacles[i]),"burst",.85);frame.gold+=30*frame.obstacles[i].size;
            frame.obstacles.removeAt(i);
        }
        if(frame.focus && !find(frame.focus->id) && !rock(frame.focus->id))frame.focus.reset();
    }
    static double segmentGap(QPointF a,QPointF b,QPointF c){
        auto v=b-a;
        double u=qBound(0.,QPointF::dotProduct(c-a,v)/qMax(.00000001,QPointF::dotProduct(v,v)),1.);
        return dist(a+u*v,c);
    }
    static double edgeGap(const Obstacle& o,QPointF pos){
        auto d=pos-center(o);
        double r=.5*o.size-.08;
        return std::hypot(qMax(0.,qAbs(d.x())-r),qMax(0.,qAbs(d.y())-r));
    }
    void breakable(Obstacle& o,double damage){
        if(o.health<=0)return;
        o.health-=qRound(damage);fx(center(o),"hit",.36,.19);
    }
    void fire(Tower& t,double dt){
        t.frost=qMax(0.,t.frost-dt);t.kick=qMax(0.,t.kick-dt);
        if(t.disabled>0){t.disabled=qMax(0.,t.disabled-dt);return;}
        const bool jammed=frame.boss.grid>0 && frame.boss.zone.contains(t.cell);
        t.cooldown-=dt*(t.frost>0?.48:1.)*(jammed?.6:1.);
        const auto origin=ui.scene->firingCell(t.cell);
        int id=0;QPointF aim;double best=-1;
        for(auto& e:frame.enemies)if(e.health>0 && dist(origin,e.position)<=reach(t)){
            double score=frame.focus && frame.focus->id==e.id.toInt()?1e6:e.progress;
            if(score>best){best=score;id=e.id.toInt();aim=e.position;}
        }
        if(frame.focus)if(auto o=rock(frame.focus->id);o && dist(origin,center(*o))<=reach(t)){
            aim=center(*o);id=o->id.toInt();
        }
        if(!id)return;
        if(aim!=origin){
            const auto transform=gridTransform(map);
            const double angle=90-QLineF(transform.map(origin),transform.map(aim)).angle();
            double delta=std::remainder(angle-t.bearing,360.);
            t.bearing+=t.cooldown<=0?delta:delta*qMin(1.,dt*22);
        }
        if(t.cooldown>0)return;
        const bool sun=t.type=="sun",moon=t.type=="moon",fan=t.type=="fan",bomb=t.type=="bomb";
        double power=(sun?20:moon?10:fan?22:bomb?48:17)*(1+.74*(t.level-1))*(1+.15*attackBonus);
        t.cooldown=(sun?.85:moon?.95:fan?.8:bomb?1.5:.45)*(1-.08*(t.level-1))/(1+.15*hasteBonus);
        t.kick=.19;
        if(sun){
            fx(origin,"sun",reach(t),.45);
            Projectile wave{"sun",origin,{},0,power,reach(t),0,{}};
            wave.duration=.45;shots<<wave;
            return;
        }
        QPointF dir=(aim-origin)/qMax(.001,dist(aim,origin));
        Projectile shot{t.type,origin,dir,id,power,fan?reach(t)+1.6:20,moon?2+t.level:0,{}};
        shot.launch=origin;shot.landing=aim;
        shot.duration=.29+.063*dist(origin,aim);
        shots.append(shot);
    }
    bool fly(Projectile& b,double dt){
        const bool fan=b.type=="fan",moon=b.type=="moon",bomb=b.type=="bomb";
        if(b.type=="sun"){
            double last=b.elapsed/b.duration*b.remaining;
            b.elapsed+=dt;
            double radius=qMin(1.,b.elapsed/b.duration)*b.remaining;
            for(auto& e:frame.enemies){
                double distance=dist(e.position,b.pos),body=.31*monsterSpec(e.kind).scale;
                int id=e.id.toInt();
                if(distance-body<=radius && distance+body>=last && !b.pierced.contains(id)){
                    hit(e,b.damage);b.pierced.insert(id);
                }
            }
            for(auto& obstacle:frame.obstacles){
                int id=obstacle.id.toInt();
                if(edgeGap(obstacle,b.pos)<=radius && !b.pierced.contains(id)){
                    breakable(obstacle,b.damage);b.pierced.insert(id);
                }
            }
            return b.elapsed<b.duration;
        }
        auto e=find(b.target);auto o=rock(b.target);
        b.elapsed+=dt;
        if(!fan && !bomb && !e && !o)return false;
        QPointF aim=e?e->position:o?center(*o):b.landing;
        const double d=dist(b.pos,aim),step=dt*(moon?9:fan?9.8:13);
        QPointF from=b.pos;
        b.remaining-=step;
        double lift=0;
        if(bomb){
            // Track the target before landing, but never chase it across a portal.
            if(e && dist(aim,b.landing)>3){e=nullptr;b.target=0;aim=b.landing;}
            b.landing=aim;
            const double u=qMin(1.,b.elapsed/b.duration);
            b.pos=b.launch+(aim-b.launch)*u;
            lift=4*u*(1-u)*qMin(1.7,.7+.25*dist(b.launch,aim));
        }else b.pos+=fan?b.velocity*step:(aim-b.pos)*qMin(1.,step/qMax(.001,d));
        const auto visual=b.pos-QPointF(0,lift);
        if(!bomb)frame.effects.append({from,b.pos,b.type,0,.082,0});
        if((bomb && b.elapsed<b.duration)||(!bomb && (fan || d>step)))
            frame.missiles.append({from,visual,b.type,b.elapsed,b.duration,lift});
        if(fan){
            for(auto& victim:frame.enemies)if(segmentGap(from,b.pos,victim.position)<=.29+.31*monsterSpec(victim.kind).scale && !b.pierced.contains(victim.id.toInt())){
                hit(victim,b.damage);b.pierced.insert(victim.id.toInt());
            }
            for(auto& obstacle:frame.obstacles){
                int id=obstacle.id.toInt();
                if(!b.pierced.contains(id) && edgeGap(obstacle,b.pos)<=.30){
                    breakable(obstacle,b.damage);b.pierced.insert(id);
                }
            }
            return b.remaining>0;
        }
        if(bomb?b.elapsed<b.duration:d>step)return b.remaining>0;
        if(o){o->health-=qRound(b.damage);fx(aim,"hit",.45);}
        if(e)hit(*e,b.damage,moon);
        if(bomb){
            fx(aim,"blast",1.4,.42);
            for(auto& other:frame.enemies)if(&other!=e && dist(other.position,aim)<=1.4+.31*monsterSpec(other.kind).scale)hit(other,b.damage*.72);
            for(auto& obstacle:frame.obstacles)if(&obstacle!=o && edgeGap(obstacle,aim)<=1.4)breakable(obstacle,b.damage*.72);
        }
        if(moon && e && b.jumps-->0){
            double near=3.4;int next=0;
            for(auto& other:frame.enemies)if(&other!=e && other.health>0 && dist(other.position,aim)<near){
                next=other.id.toInt();near=dist(other.position,aim);
            }
            if(next){b.target=next;b.damage*=.86;return true;}
        }
        return false;
    }
    void tick(double dt){
        if(frame.paused)return;
        frame.clock+=dt;
        frame.missiles.clear();
        if(map.cloud)faults();
        if(frame.canNextWave && (frame.countdown-=dt)<=0){
            ++frame.wave;frame.canNextWave=false;frame.countdown=0;spawned=0;
            count=9+level+frame.wave*3;nextSpawn=0;
            saveCheckpoint();
            ui.receiveEvent({EventKind::Wave,frame.wave==frame.totalWaves?"最后一波 · 首领突破防线会扣 6 点生命":rushWave()?"突袭波 · 重甲开路，快怪紧随":""});
        }
        for(int i=0;i<frame.gatesOpen.size();++i)frame.gatesOpen[i]=std::fmod(frame.clock+i*2,7.)<2.55;
        for(int i=frame.effects.size()-1;i>=0;i--){
            auto& s=frame.effects[i];s.age+=dt;if(s.age>=s.life)frame.effects.removeAt(i);
        }
        if(!testing && !ui.scene->selected && !frame.focus && frame.clock>3 && frame.wave==0 && !ui.notice->text().isEmpty())ui.receiveEvent({EventKind::Notice,""});
        if(!frame.canNextWave && spawned<count && (nextSpawn-=dt)<=0){
            spawn();nextSpawn=rushWave() && (spawned-1)%12<2?.28:spawnInterval();
        }
        for(auto& e:frame.enemies)move(e,dt);
        updateBoss(dt);
        for(auto& t:frame.towers)fire(t,dt);
        for(int i=shots.size()-1;i>=0;i--)if(!fly(shots[i],dt))shots.removeAt(i);
        reap();
        if(!frame.health){finish(false);return;}
        if(!frame.canNextWave && spawned==count && frame.enemies.isEmpty() && !frame.boss.pending && frame.boss.death<=0){
            if(frame.wave==frame.totalWaves){finish(true);return;}
            frame.canNextWave=true;frame.countdown=3;frame.gold+=60+45*waveBonus;
            ui.receiveEvent({EventKind::Wave,QString("守住了！奖励 %1 金币").arg(60+45*waveBonus)});
        }
    }
    void finish(bool won){
        playing=false;
        if(won && level<4){
            ui.receiveFrame(frame);ui.presentLatest();offer();return;
        }
        ui.receiveFrame(frame);
        ui.receiveEvent({EventKind::Result,runName(level)+(won?" · 守护成功":" · 萝卜失守"),won});
    }
    bool vacant(QPoint pos){
        if(frame.broken(pos) || !map.canBuild(pos,frame.platformsFlipped))return false;
        for(auto& t:frame.towers)if(t.cell==pos)return false;
        for(auto& o:frame.obstacles)if(o.bounds().contains(pos))return false;
        return true;
    }
    void handle(const Command& c){
        if(changing)return;
        if(c.action==Action::Start){begin(1);return;}
        if(c.action==Action::Quit){playing=false;return;}
        if(!playing)return;
        if(c.action==Action::Resume)frame.paused=false;
        if(c.action==Action::Speed)frame.speed=c.speed;
        if(frame.paused)return;
        switch(c.action){
        case Action::Pause:frame.paused=true;break;
        case Action::NextWave:break;
        case Action::FocusFire:
            if(frame.focus && frame.focus->matches(c.targetKind,c.targetId))frame.focus.reset();
            else if(find(c.targetId)||rock(c.targetId))frame.focus=FocusTarget{c.targetKind,c.targetId};
            break;
        case Action::Build:
            if(c.towerType=="bomb" && cannonCount(frame)>=cannonLimit)break;
            for(auto& t:ui.kit)if(c.towerType==t.id && frame.gold>=t.buildCost && vacant(c.cell)){
                frame.gold-=t.buildCost;
                frame.towers.append({QString::number(++serial),t.id,c.cell,1,t.buildCost,t.buildCost*7/10});
                fx(c.cell,"burst",.6);ui.scene->selected.reset();ui.receiveEvent({EventKind::Notice,""});
            }break;
        case Action::Sell:case Action::Upgrade:
            for(int i=0;i<frame.towers.size();++i){
                auto& t=frame.towers[i];if(t.id!=c.towerId)continue;
                if(c.action==Action::Sell){frame.gold+=t.refund;frame.towers.removeAt(i);ui.scene->selected.reset();}
                else if(t.level<3 && frame.gold>=t.upgradeCost){
                    frame.gold-=t.upgradeCost;t.refund+=t.upgradeCost*7/10;t.level++;
                    t.upgradeCost=t.level<3?t.upgradeCost*3/2:0;fx(t.cell,"burst",.9);
                }
                break;
            }break;
        case Action::RotatePlatforms:
            if(map.platforms && !ui.scene->rotating()){
                for(auto& t:frame.towers)if(map.platforms->contains(t.cell,frame.platformsFlipped))
                    t.cell=map.platforms->opposite(t.cell);
                frame.platformsFlipped=!frame.platformsFlipped;
            }break;
        default:break;
        }
        ui.receiveFrame(frame);ui.presentLatest();
    }
public:
    Campaign(InterfaceWindow& w,bool testMode):ui(w),testing(testMode){
        ui.initAdventure();ui.onBonus=[this](int index){choose(index);};
        ui.onRetry=[this]{retryCheckpoint();};ui.onJump=[this](int n){jumpTo(n);};
        ui.scene->dismissOnOutside=true;ui.unlock(1);
        qApp->installEventFilter(&ui);
        curtain=new Curtain(&ui);
        fade.setStartValue(0.);fade.setEndValue(1.);fade.setDuration(1800);
        QObject::connect(&fade,&QVariantAnimation::valueChanged,[this](QVariant value){
            const double u=value.toDouble();
            curtain->setGeometry(ui.rect());
            curtain->opacity=qMin(1.,qMin(u,1-u)/.34);
            curtain->update();
            if(u>=.48 && !playing)begin(level+1);
        });
        QObject::connect(&fade,&QVariantAnimation::finished,[this]{
            changing=false;curtain->hide();ui.pages->setEnabled(true);elapsed.restart();
        });
        ui.onCommand=[this](const Command& c){handle(c);};
        timer.setTimerType(Qt::PreciseTimer);
        QObject::connect(&timer,&QTimer::timeout,[this]{
            if(!playing || changing)return;
            double left=qMin(.1,elapsed.restart()*.001)*frame.speed;
            if(frame.paused)return;
            while(left>0 && playing){double dt=qMin(left,1./90);tick(dt);left-=dt;}
            if(playing)ui.receiveFrame(frame);
        });
        if(!testing)timer.start(16);
    }
    int test();
};
#include "campaign_test.inl"




