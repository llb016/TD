#pragma once
#include <QPainter>
inline QPixmap gardenCannon(int rank){
    static QPixmap cache[3];
    QPixmap& out=cache[qBound(1,rank,3)-1];
    if(!out.isNull())return out;
    out=QPixmap(256,256);out.fill(Qt::transparent);
    QPainter p(&out);p.setRenderHint(QPainter::Antialiasing);
    p.scale(2.56,2.56);p.translate(50,50);
    QColor edge("#182436"),gold("#ebb763");
    QLinearGradient steel(-16,0,16,0);
    steel.setColorAt(0,QColor("#24384a"));steel.setColorAt(.29,QColor("#a8bec7"));
    steel.setColorAt(.52,QColor("#50657b"));steel.setColorAt(1,QColor("#182537"));
    QLinearGradient brass(-18,0,18,0);
    brass.setColorAt(0,QColor("#a5672c"));brass.setColorAt(.36,QColor("#ffe2a0"));brass.setColorAt(1,QColor("#be762c"));
    p.setPen(QPen(edge,3));p.setBrush(QColor("#35485d"));
    p.drawPolygon(QPolygonF{{-37,-8},{-24,-20},{24,-20},{37,-8},{37,29},{22,44},{-22,44},{-37,29}});
    for(int side:{-1,1}){
        p.setBrush(steel);p.drawRoundedRect(QRectF(31*side-10,-9,20,44),5,5);
        for(int i=0;i<4;i++)p.drawLine(31*side-9,0+8*i,31*side+9,0+8*i);
    }
    p.setBrush(brass);p.drawEllipse(QPointF(0,13),29,29);
    QRadialGradient dome(-7,0,35);dome.setColorAt(0,QColor("#a2bcc9"));dome.setColorAt(1,edge);
    p.setBrush(dome);p.drawEllipse(QPointF(0,13),24,24);
    p.setBrush(steel);p.drawRoundedRect(QRectF(-13,-39,26,51),5,5);
    p.setBrush(brass);p.drawRoundedRect(QRectF(-17,-12,34,9),2,2);
    p.drawRoundedRect(QRectF(-18,-44,36,15),4,4);
    p.setBrush(edge);p.drawEllipse(QPointF(0,-41),17,6);
    p.setBrush(QColor("#080e16"));p.setPen(QPen(gold,1.6));p.drawEllipse(QPointF(0,-41),12,3.8);
    p.setPen(QPen(gold,3.5,Qt::SolidLine,Qt::RoundCap));
    for(int i=0;i<rank;i++)p.drawLine(8*i-4*(rank-1),21,8*i-4*(rank-1),28);
    return out;
}
