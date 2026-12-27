#pragma once

#include <QPainterPath>
#include <QPixmap>

class QPainter;
enum class ObstacleKind;

namespace SpringArt {
enum class Terrain { Meadow, Lake, Creek, Cloud };
QPixmap board(QSize size,const QPainterPath& road,Terrain terrain);
void water(QPainter& painter,const QRectF& bounds,qreal boardHeight);
void gate(QPainter& painter,QPointF center,int pair,bool textured);
void wing(QPainter& painter,const QRectF& deck,QPointF pivot);
void pivot(QPainter& painter,QPointF center);
void battleBar(QPainter& painter,const QRectF& bounds,Terrain terrain);
void battleTitle(QPainter& painter,const QRectF& bounds,const QString& title);
void battleStats(QPainter& painter,const QRectF& bounds,const QString& gold,const QString& health,const QString& wave);
void goal(QPainter& painter,QPointF center);
void enemy(QPainter& painter,QPointF center,bool runner,qreal health);
void obstacle(QPainter& painter,QPointF center,ObstacleKind kind,int size);
void tower(QPainter& painter,QPointF center,const QString& type,const QString& icon,int level,double angle=0,double kick=0);
}
