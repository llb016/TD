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
    bool cube=false;

    bool canBuild(QPoint cell,bool flipped) const {
        if(cube)return CubeLayout::canBuild(cell);
        return buildable.contains(cell) || (platforms && platforms->contains(cell,flipped));
    }
};
struct Tower {
    QString id, type;
    QPoint cell;
    int level=1, upgradeCost=0, refund=0;
};
struct EnemyType { QString name, icon; };
struct Enemy {
    QString id;
    MonsterKind kind=MonsterKind::Normal;
    QPointF position;
    double health=90, maxHealth=90;
    QString type;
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
struct Frame {
    bool continuousCoordinates=false;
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
