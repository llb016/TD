#include "art.h"
#include "towers.h"
#include <QApplication>
#include <QElapsedTimer>
#include <QImage>
#include <QIcon>
#include <QKeyEvent>
#include <QLineF>
#include <QMouseEvent>
#include <QPushButton>
#include <QTimer>
#include <algorithm>
#include <cmath>
#include <optional>

namespace {
constexpr int W=1280,H=760;
const QColor ink("#314c40"), white("#fff8e4"), soft("#587568");
constexpr int totalWaves=3, perWave=6;
using Kind=MonsterKind;
constexpr Kind waves[totalWaves][perWave]={
    {Kind::Normal,Kind::Normal,Kind::Runner,Kind::Frost,Kind::Normal,Kind::Tank},
    {Kind::Normal,Kind::Runner,Kind::Splitter,Kind::Normal,Kind::Frost,Kind::Tank},
    {Kind::Runner,Kind::Splitter,Kind::Frost,Kind::Tank,Kind::Normal,Kind::Boss}
};
constexpr qreal frostRadius=116, frostDuration=3, frostSpeed=.55;
constexpr int carrotHealth=totalWaves*perWave+2;
constexpr qreal biteDuration=.54;
constexpr qreal barrierPeriod=6., barrierClosed=3.5;
QString trc(const char* text) { return QString::fromUtf8(text); }

struct ObstacleSpec {
    const char* name;
    int maxHealth;
    int reward;
};
constexpr std::array<ObstacleSpec,5> obstacleSpecs{{
    {"小石头",80,30}, {"大树",180,65}, {"栅栏",60,25},
    {"大石头",220,80}, {"水井",110,40}
}};
const ObstacleSpec& obstacleSpec(ObstacleKind kind) {
    return obstacleSpecs[static_cast<std::size_t>(kind)];
}

struct Enemy {
    int route=0, part=0;
    Kind kind=Kind::Normal;
    qreal progress=0, speed=0;
    int health=monsterSpec(kind).health;
    qreal slowedUntil=0;
};
struct Bite {
    qreal started;
    Kind kind;
    int side;
    int damage;
};
struct FrostBurst {QPointF position; qreal started;};

class Game : public QWidget {
public:
    Game() {
        setWindowTitle(trc("保卫萝卜 · 春芽秘径"));
        setFocusPolicy(Qt::StrongFocus);
        setAttribute(Qt::WA_OpaquePaintEvent);
        startBtn=button("开始游戏",true,[this]{start();});
        demoBtn=button("怪兽演练",false,[this]{start(true);});
        backBtn=button("返回菜单",false,[this]{menu();});
        pauseBtn=button("暂停",false,[this]{togglePause();});
        replayBtn=button("再玩一次",true,[this]{start(demo);});
        endBackBtn=button("返回菜单",false,[this]{menu();});
        for(int i=0;i<int(towerSpecs.size());++i) {
            buildBtns[i]=button("",false,[this,i]{build(i);});
            for(int tier=0;tier<3;++tier) {
                towerArt[i][tier]=Art::towerSprite(QStringLiteral(":/towers/%1-%2.png")
                    .arg(QString::fromLatin1(towerSpecs[i].image)).arg(tier+1));
            }
            buildBtns[i]->setIcon(QIcon(towerArt[i][0]));
        }
        upgradeBtn=button("",true,[this]{upgrade();});
        removeBtn=button("",false,[this]{removeTower();});
        closeCellBtn=button("退出",false,[this]{clearSelection();});
        resize(1160,689);setMinimumSize(760,455);
        staticBackground=QImage(W,H,QImage::Format_RGB32);
        QPainter bp(&staticBackground);bp.setRenderHint(QPainter::Antialiasing);Art::bambooClearing(bp);bp.end();
        menuBackground=QImage(W,H,QImage::Format_RGB32);
        QPainter sky(&menuBackground);sky.setRenderHint(QPainter::Antialiasing);Art::gardenSky(sky);sky.end();
        boardLayer=QImage(W,H,QImage::Format_ARGB32_Premultiplied);boardLayer.fill(Qt::transparent);
        QPainter mp(&boardLayer);mp.setRenderHint(QPainter::Antialiasing);Art::board(mp,level);mp.end();
        menu();
        clock.start();
        connect(&timer,&QTimer::timeout,this,[this]{
            const auto dt=std::min(.05,clock.restart()/1000.);
            advance(dt);update();
        });
        timer.start(16);
    }

    bool smoke() {
        timer.stop();
        if(!startBtn->isVisibleTo(this))return false;
        startBtn->click();
        clickCell({2,3});
        if (!selected || *selected!=QPoint(2,3) || !level.buildable(*selected)) return false;
        clickCell(level.gates[0]);
        if (!selected || level.buildable(*selected))return false;
        clickCell(level.gates[0]);
        if(selected) return false;
        for(const auto& set:towerArt)for(const auto& pix:set)if(pix.isNull())return false;
        const QPoint slot{6,7}, other{8,7};
        clickCell(slot);
        if(!hasCellMenu() || !buildBtns[0]->isEnabled())return false;
        buildBtns[0]->click();
        if(selected || towers[cellIndex(slot)].level!=1 || gold!=openingGold-100)return false;
        clickCell(slot);upgradeBtn->click();upgradeBtn->click();
        if(towers[cellIndex(slot)].level!=3 || gold!=60 || upgradeBtn->isEnabled())return false;
        closeCellBtn->click();
        if(selected)return false;
        clickCell(other);buildBtns[1]->click();
        if(buildBtns[1]->isEnabled() || towers[cellIndex(other)].placed() || gold!=60)return false;
        enemies={{0,0,Kind::Normal,0,150},{0,0,Kind::Normal,0,150}};
        defeatEnemy(0);defeatEnemy(0);defeatEnemy(0);
        if(!enemies.isEmpty() || gold!=60+2*killReward || !buildBtns[0]->isEnabled())return false;
        buildBtns[0]->click();
        clickCell(other);upgradeBtn->click();
        if(upgradeBtn->isEnabled() || towers[cellIndex(other)].level!=1 || gold!=10)return false;
        removeBtn->click();
        if(selected || towers[cellIndex(other)].placed() || gold!=70)return false;
        clickCell(slot);removeBtn->click();removeBtn->click();
        if(towers[cellIndex(slot)].placed() || gold!=130)return false;
        clickCell(slot);buildBtns[0]->click();
        if(towers[cellIndex(slot)].level!=1 || gold!=30)return false;
        start();
        if(gold!=openingGold || towers[cellIndex(slot)].placed() || selected)return false;
        enemies={{0,0,Kind::Frost,90,150},{0,0,Kind::Normal,110,150},
                 {1,0,Kind::Normal,110,150},{0,0,Kind::Splitter,135,150}};
        damageEnemy(0,90);
        if(enemies.size()!=3 || frostBursts.size()!=1 ||
           enemies[0].slowedUntil!=age+frostDuration || enemies[1].slowedUntil!=0)return false;
        next=999;
        advance(.1);
        if(std::abs(enemies[0].progress-(110+15*frostSpeed))>.01 ||
           std::abs(enemies[1].progress-125)>.01)return false;
        const auto parent=enemies[2];
        damageEnemy(2,90);
        if(enemies.size()!=3 || enemies[2].health!=30)return false;
        damageEnemy(2,30);
        if(enemies.size()!=4 || gold!=openingGold+2*killReward)return false;
        for(int child:{2,3}) {
            const auto& e=enemies[child];
            if(e.kind!=Kind::Mini || e.progress!=parent.progress ||
               e.route!=parent.route || e.part!=parent.part || e.slowedUntil!=parent.slowedUntil)return false;
        }
        start();
        for(const auto& obstacle:level.obstacles) {
            const auto cell=obstacle.cell;
            const auto& spec=obstacleSpec(obstacle.kind);
            const auto footprint=obstacle.cells();
            for(int y=footprint.top();y<=footprint.bottom();++y)
                for(int x=footprint.left();x<=footprint.right();++x)
                    if(!level.buildable({x,y}) || activeObstacle({x,y})!=&obstacle)return false;
            if(obstacleHealth[cellIndex(cell)]!=spec.maxHealth)return false;
            clickCell(cell);
            const int balance=gold;
            build(0);
            if(hasCellMenu() || towers[cellIndex(cell)].placed() || gold!=balance)return false;
            damageObstacle(footprint.bottomRight(),spec.maxHealth-1);
            if(hasCellMenu() || obstacleHealth[cellIndex(cell)]!=1 || gold!=balance)return false;
            damageObstacle(cell,1);
            damageObstacle(footprint.bottomRight(),1);
            if(!hasCellMenu() || gold!=balance+spec.reward)return false;
            for(int y=footprint.top();y<=footprint.bottom();++y)
                for(int x=footprint.left();x<=footprint.right();++x)
                    if(obstacleBlocks({x,y}))return false;
            buildBtns[0]->click();
            if(!towers[cellIndex(cell)].placed())return false;
            clickCell(cell);removeBtn->click();
        }
        start();
        for(const auto& obstacle:level.obstacles)if(!obstacleBlocks(obstacle.cell))return false;
        for(int x=4;x<=16;++x)if(!level.buildable({x,7}))return false;
        if(level.buildable({3,7}) || level.buildable({17,7}))return false;
        for(int route:{0,1}) {
            const auto& r=level.routes[route];
            for(int part:{0,1}) {
                const auto f=r.forks[part];
                const auto& b=level.barriers[f.barrier];
                const auto& path=r.parts[part];
                const auto& branch=level.routes[f.branch].parts[part];
                if(QLineF(path.pointAtPercent(path.percentAtLength(f.distance)),
                          branch.pointAtPercent(branch.percentAtLength(f.distance))).length()>=1)return false;
                for(bool open:{false,true}) {
                    age=barrierPeriod-b.phase+(open?barrierClosed+.1:.3);
                    next=999;
                    enemies={{route,part,Kind::Normal,f.distance-1,150}};
                    advance(.2);
                    if(enemies[0].route!=(open?f.branch:route) || enemies[0].progress<=f.distance)return false;
                    if(!open) {
                        age=barrierPeriod-b.phase+barrierClosed+.1;
                        advance(.2);
                        if(enemies[0].route!=route)return false;
                    }
                }
            }
        }
        const auto& lowerShortcut=level.routes[3].parts.first();
        if(lowerShortcut.pointAtPercent(1)!=Level::center(level.goal) ||
           lowerShortcut.boundingRect().right()>Level::center(level.goal).x())return false;
        start();
        for(int i=0;i<2;++i) {
            const auto& r=level.routes[i];
            if(r.parts[0].pointAtPercent(1)!=Level::center(level.in[i]) ||
               r.parts[1].pointAtPercent(0)!=Level::center(level.out[i]))return false;
        }
        advance(.8);
        if(enemies.isEmpty())return false;
        pauseBtn->click();
        const auto frozen=enemies[0].progress;
        advance(2);
        if(enemies[0].progress!=frozen)return false;
        pauseBtn->click();
        for(int i=0;i<1200 && bites.isEmpty();++i)advance(1./60);
        if(bites.isEmpty() || hp!=carrotHealth-passed)return false;
        for(int i=0;i<7200 && !finished;++i)advance(1./60);
        if(!finished || !bites.isEmpty() || passed!=totalWaves*perWave || hp!=carrotHealth-passed-1 || gold!=openingGold ||
           jumpCount[0]==0 || jumpCount[1]==0)return false;
        replayBtn->click();
        if(finished || wave!=1 || passed!=0 || hp!=carrotHealth || !bites.isEmpty() || !enemies.isEmpty() || selected)return false;
        backBtn->click();
        return !playing && startBtn->isVisibleTo(this);
    }
    bool snapshots(const QString& path) {
        timer.stop();resize(W,H);
        const bool a=grab().save(path+"/menu.png");
        start();
        for(int i=0;i<335;++i)advance(1./60);
        clickCell({6,7});buildBtns[0]->click();
        clickCell({8,7});buildBtns[1]->click();
        clickCell({6,7});upgradeBtn->click();
        clickCell({10,7});
        const bool b=grab().save(path+"/map.png");
        clickCell({6,7});
        const bool c=grab().save(path+"/upgrade.png");
        clickCell({5,7});
        const bool d=grab().save(path+"/obstacles.png");
        clearSelection();
        for(int i=0;i<3600 && (passed<9 || bites.isEmpty() || age-bites.last().started<.16);++i)
            advance(1./60);
        const bool e=grab().save(path+"/carrot-bite.png");
        start(true);
        enemies={{0,0,Kind::Normal,55,151},{0,0,Kind::Runner,150,234},
                 {0,0,Kind::Frost,245,151},{0,0,Kind::Tank,341,133},
                 {0,0,Kind::Splitter,430,151},{0,0,Kind::Boss,495,145}};
        return grab().save(path+"/monsters.png") && e && d && c && b && a;
    }
protected:
    void resizeEvent(QResizeEvent*) override { arrange(); }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);p.fillRect(rect(),QColor("#244739"));
        p.setRenderHint(QPainter::Antialiasing);p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.translate(origin());p.scale(scale(),scale());
        p.drawImage(QPoint(0,0),playing?staticBackground:menuBackground);
        if(playing)drawGame(p);else drawMenu(p);
    }
    void mousePressEvent(QMouseEvent* e) override {
        if(e->button()!=Qt::LeftButton || !playing || finished || paused)return;
        auto q=(e->position()-origin())/scale();
        if(hasCellMenu() && cellMenuRect().contains(q))return;
        if(demo) {
            for(int i=enemies.size()-1;i>=0;--i) {
                const auto& enemy=enemies[i];
                if(QLineF(enemyPosition(enemy)-QPointF(0,8),q).length()<=23*monsterSpec(enemy.kind).scale) {
                    damageEnemy(i,90);
                    return;
                }
            }
        }
        if(Level::grid().contains(q)) {
            const QPoint c(int((q.x()-Level::left)/Level::tile),int((q.y()-Level::top)/Level::tile));
            if(Level::contains(c))clickCell(c);
        } else if(selected) clearSelection();
    }
    void keyPressEvent(QKeyEvent* e) override {
        if(!e->isAutoRepeat() && e->key()==Qt::Key_Escape && selected && playing && !paused && !finished) {
            clearSelection();return;
        }
        if(!e->isAutoRepeat() && playing && !finished && (e->key()==Qt::Key_Space || e->key()==Qt::Key_Escape)) {
            togglePause();return;
        }
        QWidget::keyPressEvent(e);
    }
private:
    Level level;
    QTimer timer;
    QElapsedTimer clock;
    QImage staticBackground,menuBackground,boardLayer;
    QPushButton *startBtn,*demoBtn,*backBtn,*pauseBtn,*replayBtn,*endBackBtn;
    QPushButton *upgradeBtn,*removeBtn,*closeCellBtn;
    std::array<QPushButton*,towerSpecs.size()> buildBtns{};
    std::array<std::array<QPixmap,3>,towerSpecs.size()> towerArt{};
    std::array<Tower,Level::cols*Level::rows> towers{};
    std::array<int,Level::cols*Level::rows> obstacleHealth{};
    QVector<Enemy> enemies;
    QVector<Bite> bites;
    QVector<FrostBurst> frostBursts;
    std::optional<QPoint> selected;
    std::array<qreal,2> flash{};
    std::array<int,2> jumpCount{};
    bool playing=false,paused=false,finished=false,demo=false;
    int hp=carrotHealth,wave=1,spawned=0,passed=0,gold=openingGold;
    int lastRefund=0;
    QPointF refundPosition;
    qreal refundUntil=0;
    qreal age=0, ambient=0, next=.65;

    qreal scale() const {return std::min(width()/qreal(W),height()/qreal(H));}
    QPointF origin() const {return {(width()-W*scale())/2,(height()-H*scale())/2};}
    template<class Callback> QPushButton* button(const char* title,bool main,Callback cb) {
        auto b=new QPushButton(trc(title),this);
        b->setCursor(Qt::PointingHandCursor);b->setProperty("primary",main);
        connect(b,&QPushButton::clicked,this,cb);
        return b;
    }
    void place(QPushButton* b,QRectF r) {
        const auto s=scale();const auto o=origin();
        b->setGeometry(QRectF(o+r.topLeft()*s,r.size()*s).toAlignedRect());
        if(b==backBtn || b==pauseBtn) {
            b->setStyleSheet(QString(
                "QPushButton{color:#effff5;background:#156862;border:2px solid #8ddaca;"
                "border-radius:%1px;font:700 %2px 'Microsoft YaHei UI';}"
                "QPushButton:hover,QPushButton:focus{background:#258579;}QPushButton:pressed{background:#0e514e;}")
                .arg(qRound(21*s)).arg(qRound(16*s)));
            return;
        }
        const bool large=b->property("primary").toBool();
        b->setStyleSheet(QString(
            "QPushButton{color:%1;background:%2;border:2px solid %3;border-bottom:4px solid %4;"
            "border-radius:%5px;font:700 %6px 'Microsoft YaHei UI';}"
            "QPushButton:hover{background:%7;}QPushButton:pressed{background:%8;border-bottom-width:2px;}"
            "QPushButton:disabled{color:#777c75;background:#d9dcd4;border-color:#c1c5bb;}"
            "QPushButton:focus{border-color:#6e9e64;}").arg(
                large?"#65421c":"#3f604c",large?"#ffd67f":"#fff5da",
                large?"#ffe9a8":"#fef9eb",large?"#d99444":"#b9c48f")
                .arg(qRound((large?21:16)*s)).arg(qRound((large?23:17)*s))
                .arg(large?"#ffe39a":"#ffffff",large?"#f9c66d":"#e7ecc5"));
    }
    void arrange() {
        place(startBtn,{208,443,278,68});
        place(demoBtn,{208,516,278,34});
        place(backBtn,{964,57,115,46});place(pauseBtn,{1090,57,100,46});
        place(replayBtn,{446,423,184,56});place(endBackBtn,{646,423,184,56});
        arrangeCellMenu();
    }
    void buttons() {
        startBtn->setVisible(!playing);
        demoBtn->setVisible(!playing);
        backBtn->setVisible(playing && !finished);pauseBtn->setVisible(playing && !finished);
        replayBtn->setVisible(playing && finished);endBackBtn->setVisible(playing && finished);
        pauseBtn->setText(paused?trc("继续"):trc("暂停"));
        arrange();setFocus();update();
    }
    void menu() {playing=false;paused=false;finished=false;buttons();}
    void start(bool training=false) {
        demo=training;
        playing=true;paused=finished=false;hp=carrotHealth;wave=1;spawned=passed=0;
        age=0;next=.65;flash={};jumpCount={};enemies.clear();bites.clear();frostBursts.clear();selected.reset();
        gold=openingGold;towers={};refundUntil=0;
        obstacleHealth.fill(0);
        for(const auto& obstacle:level.obstacles)
            obstacleHealth[cellIndex(obstacle.cell)]=obstacleSpec(obstacle.kind).maxHealth;
        buttons();
    }
    void togglePause() {if(!playing || finished)return;paused=!paused;buttons();}
    static int cellIndex(QPoint c) {return c.y()*Level::cols+c.x();}
    const ObstaclePlacement* activeObstacle(QPoint cell) const {
        for(const auto& obstacle:level.obstacles)
            if(obstacle.cells().contains(cell) && obstacleHealth[cellIndex(obstacle.cell)]>0)
                return &obstacle;
        return nullptr;
    }
    bool obstacleBlocks(QPoint cell) const {return activeObstacle(cell)!=nullptr;}
    static QRectF obstacleRect(const ObstaclePlacement& obstacle) {
        const auto size=obstacle.size()*Level::tile;
        return {Level::rect(obstacle.cell).topLeft(),QSizeF(size,size)};
    }
    bool hasCellMenu() const {
        return playing && !paused && !finished && selected &&
            level.buildable(*selected) && !obstacleBlocks(*selected);
    }
    QRectF cellMenuRect() const {
        const auto c=Level::rect(*selected);
        const qreal w=towers[cellIndex(*selected)].placed()?480:524, h=132;
        return {std::clamp(c.center().x()-w/2,68.,1212.-w),
                c.top()-h-9>=134 ? c.top()-h-9 : c.bottom()+9,w,h};
    }
    void arrangeCellMenu() {
        if(!closeCellBtn)return;
        const bool visible=hasCellMenu();
        const bool occupied=visible && towers[cellIndex(*selected)].placed();
        for(auto b:buildBtns)b->setVisible(visible && !occupied);
        upgradeBtn->setVisible(occupied);
        removeBtn->setVisible(occupied);
        closeCellBtn->setVisible(visible);
        if(!visible)return;
        const auto r=cellMenuRect();
        place(closeCellBtn,{r.right()-81,r.y()+11,69,33});
        if(occupied) {
            const auto& t=towers[cellIndex(*selected)];
            const bool maxed=t.level==3;
            const int cost=maxed?0:towerSpecs[t.kind].costs[t.level];
            upgradeBtn->setText(maxed?trc("已达最高等级"):trc("升至 %1 级 · %2 金币").arg(t.level+1).arg(cost));
            upgradeBtn->setEnabled(!maxed && gold>=cost);
            place(upgradeBtn,{r.x()+14,r.y()+59,246,55});
            removeBtn->setText(trc("铲除 · 返 %1 金币").arg(t.refund()));
            place(removeBtn,{r.x()+272,r.y()+59,194,55});
        } else for(int i=0;i<int(buildBtns.size());++i) {
            auto b=buildBtns[i];
            const auto& spec=towerSpecs[i];
            b->setText(trc("%1\n%2 金币").arg(trc(spec.name)).arg(spec.costs[0]));
            b->setEnabled(gold>=spec.costs[0]);
            b->setIconSize(QSize(qRound(33*scale()),qRound(33*scale())));
            place(b,{r.x()+12+i*126,r.y()+56,122,63});
        }
    }
    void clearSelection() {selected.reset();arrangeCellMenu();setFocus();update();}
    void clickCell(QPoint c) {
        if(selected && *selected==c && !towers[cellIndex(c)].placed())selected.reset();else selected=c;
        arrangeCellMenu();update();
    }
    void build(int kind) {
        if(!hasCellMenu())return;
        auto& t=towers[cellIndex(*selected)];
        const int cost=towerSpecs[kind].costs[0];
        if(t.placed() || gold<cost)return;
        gold-=cost;t={kind,1};clearSelection();
    }
    void upgrade() {
        if(!hasCellMenu())return;
        auto& t=towers[cellIndex(*selected)];
        if(!t.placed() || t.level>=3)return;
        const int cost=towerSpecs[t.kind].costs[t.level];
        if(gold<cost)return;
        gold-=cost;++t.level;arrangeCellMenu();update();
    }
    void removeTower() {
        if(!hasCellMenu())return;
        auto& t=towers[cellIndex(*selected)];
        if(!t.placed())return;
        awardCellGold(*selected,t.refund());
        t={};
        clearSelection();
    }
    void awardCellGold(QPoint cell,int amount) {
        gold+=amount;
        lastRefund=amount;
        refundPosition=Level::center(cell);
        refundUntil=age+1.35;
    }
    // Combat can call this when an obstacle takes a hit.
    void damageObstacle(QPoint cell,int damage) {
        if(!playing || paused || finished || !Level::contains(cell) || damage<=0)return;
        const auto* obstacle=activeObstacle(cell);
        if(!obstacle)return;
        auto& health=obstacleHealth[cellIndex(obstacle->cell)];
        health=std::max(0,health-damage);
        if(health==0) {
            awardCellGold(obstacle->cell,obstacleSpec(obstacle->kind).reward);
            arrangeCellMenu();
        }
        update();
    }
    QPointF enemyPosition(const Enemy& e) const {
        const auto& path=level.routes[e.route].parts[e.part];
        return path.pointAtPercent(path.percentAtLength(e.progress));
    }
    void damageEnemy(int index,int damage) {
        if(index<0 || index>=enemies.size() || damage<=0)return;
        auto& e=enemies[index];
        e.health=std::max(0,e.health-damage);
        if(e.health==0)defeatEnemy(index);
        update();
    }
    void defeatEnemy(int index) {
        if(index<0 || index>=enemies.size())return;
        const Enemy defeated=enemies[index];
        enemies.removeAt(index);
        if(defeated.kind==Kind::Frost) {
            const auto position=enemyPosition(defeated);
            frostBursts.append({position,age});
            for(auto& e:enemies) {
                if(QLineF(position,enemyPosition(e)).length()<=frostRadius)
                    e.slowedUntil=std::max(e.slowedUntil,age+frostDuration);
            }
        } else if(defeated.kind==Kind::Splitter) {
            // Both children inherit the exact route, portal segment and fork decisions.
            const qreal baseSpeed=defeated.speed/monsterSpec(defeated.kind).speedFactor;
            for(qreal spread:{.92,1.08}) {
                Enemy child{defeated.route,defeated.part,Kind::Mini,defeated.progress,
                            baseSpeed*monsterSpec(Kind::Mini).speedFactor*spread};
                child.slowedUntil=defeated.slowedUntil;
                enemies.append(child);
            }
        }
        gold+=killReward;arrangeCellMenu();update();
    }
    bool barrierOpen(int index) const {
        return barrierOpenAt(index,age);
    }
    bool barrierOpenAt(int index,qreal time) const {
        return std::fmod(time+level.barriers[index].phase,barrierPeriod)>=barrierClosed;
    }
    void advance(qreal dt) {
        ambient+=dt;
        if(!playing || paused || finished)return;
        age+=dt;
        while(!bites.isEmpty() && age-bites.first().started>=biteDuration)bites.removeFirst();
        while(!frostBursts.isEmpty() && age-frostBursts.first().started>=.65)frostBursts.removeFirst();
        for(auto& f:flash)f=std::max(0.,f-dt);
        if(hp>0 && spawned<perWave && (next-=dt)<=0) {
            const int gate=spawned%2;
            const auto kind=waves[wave-1][spawned];
            enemies.append({gate,0,kind,0,(133.+wave*18)*monsterSpec(kind).speedFactor});
            ++spawned;next=.69;
        }
        for(int i=enemies.size()-1;i>=0;--i) {
            auto& e=enemies[i];
            const auto fork=level.routes[e.route].forks[e.part];
            const auto slowTime=std::clamp(e.slowedUntil-(age-dt),0.,dt);
            const auto target=e.progress+e.speed*(dt-slowTime*(1-frostSpeed));
            if(fork.barrier>=0 && e.progress<fork.distance && target>=fork.distance) {
                const qreal normalTime=(fork.distance-e.progress)/e.speed;
                const auto arrival=age-dt+normalTime+std::min(slowTime,normalTime/frostSpeed)*(1-frostSpeed);
                if(barrierOpenAt(fork.barrier,arrival))e.route=fork.branch;
            }
            e.progress=target;
            const auto& route=level.routes[e.route];
            if(e.progress>=route.parts[e.part].length()) {
                if(e.part+1<route.parts.size()) {
                    e.progress=0;++e.part;flash[route.pair]=.44;++jumpCount[route.pair];
                } else {
                    const auto& path=route.parts[e.part];
                    const auto before=path.pointAtPercent(.98);
                    const auto goal=Level::center(level.goal);
                    const int side=std::abs(before.x()-goal.x())>1
                        ? (before.x()<goal.x()?-1:1) : (passed%2==0?-1:1);
                    const int damage=std::min(hp,e.kind==Kind::Boss?2:1);
                    if(damage>0)bites.append({age,e.kind,side,damage});
                    enemies.removeAt(i);++passed;hp-=damage;
                    if(hp==0) {
                        enemies.clear();
                        break;
                    }
                }
            }
        }
        if(hp==0 || (spawned==perWave && enemies.isEmpty())) {
            if(hp==0 || wave==totalWaves) {
                if(bites.isEmpty()) {finished=true;buttons();}
            }
            else {++wave;spawned=0;next=1.25;}
        }
    }
    void drawMenu(QPainter& p) {
        const QRectF card(73,129,549,436);
        Art::round(p,card.translated(0,9),39,QColor(59,108,83,80));
        Art::round(p,card,39,QColor("#fff5d6"),QColor("#fffbee"),3);
        const auto align=Qt::AlignLeft|Qt::AlignVCenter;
        Art::label(p,{112,169,450,47},trc("春芽秘径"),25,QColor("#527858"),800,align);
        Art::label(p,{106,220,505,119},trc("保卫萝卜"),94,ink,900,align);
        Art::label(p,{113,352,454,36},trc("在花园小径布置炮台，守护中央的萝卜。"),19,soft,650,align);
        p.setPen(QPen(QColor("#e6d39a"),2));
        p.drawLine(QPointF(112,405),QPointF(579,405));
        const auto bob=std::sin(ambient*2.7)*5;
        Art::carrot(p,{895,459+bob},3.55);
        Art::entrance(p,{1117,530},1.25);
        Art::monster(p,{1070,560},Kind::Normal,ambient,true);
        Art::monster(p,{1023,584},Kind::Frost,ambient+.6,true);
        Art::portal(p,{718,632},0,true,ambient);
        Art::portal(p,{1145,645},1,true,ambient);
        Art::star(p,{728,308},18,QColor("#fff3b5"));
        Art::star(p,{1063,357},23,QColor("#fff1ae"));
        Art::star(p,{747,430},9+std::sin(ambient*3)*2,QColor("#fff8d6"));
        Art::star(p,{1032,262},10,QColor("#fff8d6"));
    }
    void drawGame(QPainter& p) {
        Art::label(p,{89,50,203,56},trc("春芽秘径"),31,QColor("#effff5"),850,Qt::AlignLeft|Qt::AlignVCenter);
        auto stat=[&](int x,int w,const QString& caption,const QString& value,QColor col) {
            Art::round(p,{qreal(x),61,qreal(w),46},23,QColor(9,76,73,100));
            Art::round(p,{qreal(x),55,qreal(w),46},23,QColor("#176760"),QColor("#91dccc"),2);
            Art::label(p,{qreal(x+17),55,qreal(w-34),46},caption,14,QColor("#d7faed"),700,Qt::AlignLeft|Qt::AlignVCenter);
            Art::label(p,{qreal(x+17),55,qreal(w-34),46},value,22,col,850,Qt::AlignRight|Qt::AlignVCenter);
        };
        stat(300,140,trc("金币"),QString::number(gold),QColor("#ffd86f"));
        stat(451,147,trc("萝卜生命"),QString::number(hp),QColor("#ffacaa"));
        stat(609,142,trc("波次"),QStringLiteral("%1 / %2").arg(wave).arg(totalWaves),white);
        stat(762,168,trc("抵达终点"),QString::number(passed),white);
        p.drawImage(QPoint(0,0),boardLayer);
        QString obstacleHint;
        const auto* chosenObstacle=selected?activeObstacle(*selected):nullptr;
        if(selected) {
            auto r=(chosenObstacle?obstacleRect(*chosenObstacle):Level::rect(*selected)).adjusted(2,2,-2,-2);
            const bool open=level.buildable(*selected) && !chosenObstacle;
            Art::round(p,r,9,open?QColor(255,245,174,125):QColor(246,164,136,110),
                       open?QColor("#fff4b4"):QColor("#b97956"),3);
            if(open && !towers[cellIndex(*selected)].placed())Art::label(p,r,trc("+"),26,QColor("#557b55"),800);
        }
        for(const auto& obstacle:level.obstacles) {
            const int health=obstacleHealth[cellIndex(obstacle.cell)];
            if(health==0)continue;
            const auto area=obstacleRect(obstacle);
            const auto c=area.center();
            Art::obstacle(p,c,obstacle.kind,obstacle.size());
            const auto& spec=obstacleSpec(obstacle.kind);
            if(chosenObstacle==&obstacle) {
                const qreal w=area.width()-12;
                const QRectF bar(c.x()-w/2,area.bottom()-7,w,6);
                Art::round(p,bar,3,QColor("#865c47"),white,1);
                Art::round(p,{bar.x(),bar.y(),bar.width()*health/spec.maxHealth,bar.height()},3,QColor("#ef9e63"));
                obstacleHint=trc("%1 · 耐久 %2 / %3 · 破坏奖励 %4 金币")
                    .arg(trc(spec.name)).arg(health).arg(spec.maxHealth).arg(spec.reward);
            }
        }
        for(int y=0;y<Level::rows;++y)for(int x=0;x<Level::cols;++x) {
            const auto& t=towers[cellIndex({x,y})];
            if(!t.placed())continue;
            const auto c=Level::center({x,y});
            Art::grassBase(p,c);
            const auto& pix=towerArt[t.kind][t.level-1];
            const QSizeF size=QSizeF(pix.size()).scaled({46,46},Qt::KeepAspectRatio);
            p.drawPixmap(QRectF(c-QPointF(size.width()/2,size.height()/2+1),size),pix,pix.rect());
            Art::round(p,{c.x()+11,c.y()+10,17,17},7,QColor("#426852"),QColor("#fff6da"),1.5);
            Art::label(p,{c.x()+11,c.y()+10,17,17},QString::number(t.level),12,white,850);
        }
        for(int i=0;i<2;++i) {
            const auto a=Level::center(level.in[i]),b=Level::center(level.out[i]);
            if(flash[i]>0) {
                p.setBrush(Qt::NoBrush);p.setPen(QPen(i?QColor("#f6caff"):QColor("#d0fff3"),3));
                const qreal r=28+(1-flash[i]/.44)*20;
                p.drawEllipse(a,r,r);p.drawEllipse(b,r,r);
            }
            Art::entrance(p,Level::center(level.gates[i]),1.05);
            Art::portal(p,a,i,false,age);Art::portal(p,b,i,true,age);
        }
        for(int i=0;i<int(level.barriers.size());++i)
            Art::barrier(p,level.barriers[i].pos,barrierOpen(i));
        for(const auto& burst:frostBursts) {
            const qreal phase=(age-burst.started)/.65;
            const qreal radius=18+(frostRadius-18)*phase;
            p.setBrush(QColor(157,247,255,qRound(75*(1-phase))));
            p.setPen(QPen(QColor(207,255,255,qRound(230*(1-phase))),3));
            p.drawEllipse(burst.position,radius,radius);
        }
        for(const auto& e:enemies) {
            const auto& path=level.routes[e.route].parts[e.part];
            const auto t=path.percentAtLength(e.progress);
            const auto pos=path.pointAtPercent(t);
            const bool slowed=e.slowedUntil>age;
            if(slowed) {
                p.setBrush(QColor(162,245,255,105));
                p.setPen(QPen(QColor("#bbf7ff"),1));
                p.drawEllipse(pos+QPointF(0,8),20,8);
            }
            const auto& spec=monsterSpec(e.kind);
            Art::monster(p,pos,e.kind,slowed?age*.6:age,pos.x()>path.pointAtPercent(std::min(1.,t+.01)).x()+.01);
            const QRectF bar(pos.x()-15*spec.scale,pos.y()-37*spec.scale,30*spec.scale,5);
            Art::round(p,bar,2,QColor("#274e50"),QColor("#f1ffeb"),.8);
            Art::round(p,{bar.x()+1,bar.y()+1,(bar.width()-2)*e.health/spec.health,3},1,
                       slowed?QColor("#93edff"):QColor("#9be561"));
        }
        const auto goal=Level::center(level.goal);
        qreal eatenPoints=carrotHealth-hp;
        qreal flinch=0;
        for(const auto& bite:bites) {
            const qreal elapsed=age-bite.started;
            const qreal phase=std::clamp((elapsed-.12)/.20,0.,1.);
            eatenPoints-=bite.damage*(1-phase*phase*(3-2*phase));
            flinch=std::max(flinch,std::sin(phase*3.14159265));
        }
        const auto carrotPos=goal+QPointF(0,1+std::sin(age*4)*2);
        Art::carrot(p,carrotPos,.86,eatenPoints/carrotHealth,flinch);
        for(const auto& bite:bites) {
            const qreal phase=(age-bite.started)/biteDuration;
            const auto lunge=std::sin(std::min(1.,phase*1.65)*3.14159265);
            p.save();
            p.setOpacity(std::min(1.,(1-phase)*4));
            Art::monster(p,goal+QPointF(bite.side*(44-lunge*22),16-lunge*4),
                         bite.kind,age,bite.side>0);
            p.restore();
            if(phase>.24)Art::carrotCrumbs(p,carrotPos,bite.side,(phase-.24)/.76);
        }
        Art::star(p,goal+QPointF(32,-40),10,QColor("#ffef88"));
        if(age<refundUntil) {
            const auto center=refundPosition+QPointF(0,-14-(1.35-refundUntil+age)*19);
            const QRectF badge(center-QPointF(49,14),QSizeF(98,28));
            Art::round(p,badge,14,QColor("#fff1b0"),QColor("#e8b750"),1.5);
            Art::label(p,badge,trc("+%1 金币").arg(lastRefund),15,QColor("#87551c"),800);
        }
        const QString hint=!obstacleHint.isEmpty()?obstacleHint:
            selected?(level.buildable(*selected)?trc("点击按钮建造或升级，点击「退出」取消选择"):trc("道路或地图设施 · 不可建造")):
            demo?trc("怪兽演练 · 点击怪兽造成 90 点伤害"):trc("点击空地建造 · 点击障碍查看耐久");
        Art::round(p,{63,720,465,30},15,QColor("#175e58"),QColor("#73c7b4"),1);
        Art::label(p,{75,720,441,30},hint,15,QColor("#e2fff0"),700,Qt::AlignLeft|Qt::AlignVCenter);
        Art::label(p,{546,716,648,38},trc("绿灯走岔路 · 红灯走主路   /   空格键暂停或继续"),15,QColor("#e2fff0"),700,Qt::AlignRight|Qt::AlignVCenter);
        if(paused || finished) {
            p.fillRect(QRectF(0,131,W,H-131),QColor(29,63,48,126));
            Art::round(p,{414,281,452,finished?218.:154.},29,white,QColor("#fffbed"),3);
            Art::label(p,{421,303,438,62},finished?trc(hp==0?"萝卜被吃光了":"三波怪兽已结束"):trc("游戏已暂停"),38,ink,850);
            Art::label(p,{427,371,426,39},finished?trc("剩余生命 %1 · 抵达终点 %2 只").arg(hp).arg(passed):trc("点击右上角「继续」，或按空格键。"),16,soft,650);
        }
        if(hasCellMenu()) {
            const auto r=cellMenuRect();
            const auto& t=towers[cellIndex(*selected)];
            Art::round(p,r.translated(0,5),19,QColor(53,87,63,105));
            Art::round(p,r,19,white,QColor("#e3c48b"),2);
            const auto title=t.placed()?trc("%1 · %2 级").arg(trc(towerSpecs[t.kind].name)).arg(t.level):trc("建造炮台 · 初始为 1 级");
            Art::label(p,{r.x()+15,r.y()+9,r.width()-100,39},title,19,ink,800,Qt::AlignLeft|Qt::AlignVCenter);
        }
    }
};
}
int main(int argc,char* argv[]) {
    QApplication app(argc,argv);
    Game game;
    const auto args=app.arguments();
    if(args.contains("--smoke"))return game.smoke()?0:1;
    const auto snapshot=args.indexOf("--snapshots");
    if(snapshot>=0 && snapshot+1<args.size()) {
        game.show();app.processEvents();return game.snapshots(args[snapshot+1])?0:1;
    }
    game.show();
    return app.exec();
}
