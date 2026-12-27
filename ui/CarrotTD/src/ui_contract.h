#pragma once

#include "monsters.h"
#include "level.h"
#include "cube_layout.h"
#include <QString>
#include <QVector>
#include <functional>
#include <optional>

// UI-facing data only. JSON names and transport belong to the bridge team.
namespace UiData {
enum class Action { Start, Build, Upgrade, Sell, NextWave, Speed, Pause, Resume, Quit, RotatePlatforms, FocusFire };
struct Command {
    Action action;
    int level=1;
    QString towerType;
    QPoint cell;
    QString towerId;
    QString targetKind;
    int targetId=0;
    int wave=1;
    double speed=1;
};
struct TowerType {
    QString id, name, icon;
    int buildCost=0;
};
struct Portal {QPointF cell; int pair=0; bool exit=false;};
struct PlatformLayout {
    QPointF pivot;
    QVector<QRect> strips;

    // An up/down flip keeps each platform on its original left or right side.
    QPoint opposite(QPoint cell) const {
        return {cell.x(),qRound(2*pivot.y())-cell.y()};
    }
    bool contains(QPoint cell,bool flipped) const {
        const auto original=flipped?opposite(cell):cell;
        for(const auto& strip:strips)
            if(strip.contains(original))return true;
        return false;
    }
};
struct Map {
    int columns=19, rows=10;
    QVector<QVector<QPointF>> paths;
    QVector<QPoint> buildable;
    QVector<QPointF> spawns;
    QPointF goal;
    QVector<Portal> portals;
    QVector<QPointF> barriers;
    std::optional<PlatformLayout> platforms;
    bool cloud=false, cube=false, springGarden=false, creekValley=false;

    bool canBuild(QPoint cell,bool flipped) const {
        if(cube)return CubeLayout::canBuild(cell);
        return buildable.contains(cell) || (platforms && platforms->contains(cell,flipped));
    }
};
struct Tower {
    QString id, type;
    QPoint cell;
    int level=1, upgradeCost=0, refund=0;
    double cooldown=0,frost=0,kick=0,bearing=0,disabled=0;
};
struct EnemyType { QString name, icon; };
struct Enemy {
    QString id;
    MonsterKind kind=MonsterKind::Normal;
    QPointF position;
    double health=90, maxHealth=90;
    QString type;
    int route=0,leg=0;
    double distance=0,progress=0,slow=0,hurt=0,warp=0;
    bool left=false;
    double lean=0, stride=0;
    bool summoned=false;
};
struct Bullet {
    QPointF position;
    std::optional<QPointF> source;
};
struct Obstacle {
    QPoint cell;
    ObstacleKind kind=ObstacleKind::SmallRock;
    int size=1, health=100, maxHealth=100;
    QSize span;
    QString id;
    QRect bounds() const {return QRect(cell,span.isEmpty()?QSize(size,size):span);}
};
struct FocusTarget {
    QString kind;
    int id=0;
    bool matches(const QString& k,int entityId) const {return kind==k && id==entityId;}
};
struct Spark {QPointF a,b; QString type; double age=0,life=.32,radius=0;};
struct Fault { QPoint cell; double breakAt,restoreAt; bool down; int cluster=0;bool label=true; };
struct BossState {
    int stage=0,id=0,skill=0,lane=0,pending=0;
    bool used=false,elite=false;
    double entry=0,cast=0,damage=0,stun=0,armor=0,armorTime=0,grid=0,delay=0,flash=0,death=0;
    QRect zone;
};
struct Frame {
    BossState boss;
    QVector<BossState> bosses;
    const BossState* bossFor(const Enemy& e) const {
        for(const auto& b:bosses)if(b.id==e.id.toInt())return &b;
        return nullptr;
    }
    QVector<Fault> faults;
    bool broken(QPoint cell) const {
        for(auto& f:faults)if(f.cell==cell && f.down)return true;
        return false;
    }
    double clock=0, countdown=0;
    QVector<Spark> missiles;
    QVector<Spark> effects;
    bool continuousCoordinates=false;
    int shield=0;
    int gold=500, health=20, maxHealth=20, wave=1, totalWaves=3;
    bool paused=false, canNextWave=true;
    double speed=1;
    QVector<Tower> towers;
    QVector<Enemy> enemies;
    QVector<Bullet> bullets;
    QVector<Obstacle> obstacles;
    std::optional<FocusTarget> focus;
    QVector<bool> gatesOpen;
    bool platformsFlipped=false;
    int cubeStep=0;
    int cubeSecondsLeft=-1;
};
enum class EventKind { Notice, Kill, Leak, Wave, Result };
struct Event {
    EventKind kind=EventKind::Notice;
    QString message;
    bool won=false;
};
using CommandHandler=std::function<void(const Command&)>;
}
