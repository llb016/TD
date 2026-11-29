#pragma once
#include <QPainterPath>
#include <QPoint>
#include <QVector>
#include <array>

enum class ObstacleKind { SmallRock, Tree, Fence, LargeRock, Well };
struct ObstaclePlacement {
    QPoint cell;
    ObstacleKind kind;
    int size() const {return kind==ObstacleKind::Tree || kind==ObstacleKind::LargeRock ? 2 : 1;}
    QRect cells() const {return {cell,QSize(size(),size())};}
};

struct Level {
    static constexpr int cols = 19, rows = 10, tile = 58;
    static constexpr int left = 89, top = 129;
    static QRectF grid() { return {left, top, cols * tile, rows * tile}; }
    static QRectF rect(QPoint cell);
    static QPointF center(QPoint cell);
    static QPainterPath lane(const QVector<QPoint>& cells);
    static bool contains(QPoint cell);

    const QPoint goal{9,4};
    const std::array<QPoint,2> gates{{{0,1},{0,8}}};
    // Entrances are indexed by spawn. Their paired exits sit diagonally opposite.
    const std::array<QPoint,2> in{{{9,1},{8,8}}};
    const std::array<QPoint,2> out{{{11,8},{12,1}}};
    const std::array<ObstaclePlacement,17> obstacles{{
        {{1,2},ObstacleKind::Tree}, {{6,2},ObstacleKind::LargeRock},
        {{11,2},ObstacleKind::Tree}, {{15,2},ObstacleKind::LargeRock},
        {{0,5},ObstacleKind::LargeRock},
        {{3,3},ObstacleKind::SmallRock}, {{8,2},ObstacleKind::Fence},
        {{10,3},ObstacleKind::Well}, {{14,3},ObstacleKind::SmallRock},
        {{2,6},ObstacleKind::Fence}, {{5,5},ObstacleKind::SmallRock},
        {{11,5},ObstacleKind::Well}, {{16,6},ObstacleKind::SmallRock},
        {{5,7},ObstacleKind::SmallRock}, {{11,7},ObstacleKind::Fence},
        {{15,7},ObstacleKind::Fence}, {{2,9},ObstacleKind::SmallRock}
    }};
    struct Barrier { QPointF pos; qreal phase; };
    const std::array<Barrier,3> barriers{{
        {center({4,1})+QPointF(0,38),0},
        {center({3,8})-QPointF(0,55),2},
        {center({14,4})+QPointF(0,41),4}
    }};
    struct Fork { int barrier; int branch; qreal distance; };
    struct Route {
        QVector<QPainterPath> parts;
        int pair = -1;
        std::array<Fork,2> forks{{{-1,-1,0},{-1,-1,0}}};
    };
    std::array<Route,6> routes;
    QVector<QPainterPath> roads;
    Level();
    bool buildable(QPoint cell) const;
private:
    static constexpr int turnRadius = 19;
    std::array<bool,cols*rows> reserved{};
    QPainterPath addRoad(const QVector<QPoint>& cells);
};
