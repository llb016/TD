#pragma once
#include <QPainter>
#include <QPixmap>
#include "level.h"
#include "monsters.h"

namespace Art {
void round(QPainter&, QRectF, qreal, QColor, QColor = Qt::transparent, qreal = 0);
void label(QPainter&, QRectF, const QString&, int, QColor, int weight=600, int align=Qt::AlignCenter);
void star(QPainter&, QPointF, qreal, QColor);
void carrot(QPainter&, QPointF, qreal, qreal eaten=0, qreal flinch=0);
void carrotCrumbs(QPainter&, QPointF, int direction, qreal progress);
void entrance(QPainter&, QPointF, qreal);
void portal(QPainter&, QPointF, int pair, bool exit, qreal pulse);
void barrier(QPainter&, QPointF, bool open);
void monster(QPainter&, QPointF, MonsterKind, qreal, bool, int bossStage=0);
void scenery(QPainter&, QRectF, quint32, bool);
void board(QPainter&, const Level&);
void gardenSky(QPainter&);
void bambooClearing(QPainter&);
void grassBase(QPainter&, QPointF);
void obstacle(QPainter&, QPointF, ObstacleKind, int size);
QPixmap towerSprite(const QString& resource);
}
