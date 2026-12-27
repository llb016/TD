#pragma once
namespace Chiefs {
static const QStringList names={"","岩甲巨兽","森林祭司","雷暴领主","云巅魔王"};
static const QStringList skills={"","岩石护甲","森林呼唤","电磁干扰","震桥冲击"};
static const QColor tones[]={Qt::white,QColor("#ffbc50"),QColor("#65f6a7"),QColor("#9abfff"),QColor("#f98afe")};
static void stone(QPainter& p,QPointF c,double r){
    p.save();p.translate(c);p.scale(r/10,r/10);
    p.setBrush(QColor("#985234"));p.setPen(QPen(QColor("#602e26"),1.6));
    p.drawPolygon(QPolygonF{{-10,1},{-4,-9},{5,-8},{10,1},{6,9},{-5,7}});
    p.setPen(Qt::NoPen);p.setBrush(QColor("#ffcb70"));
    p.drawPolygon(QPolygonF{{-9,1},{-4,-8},{5,-7},{2,-1}});
    p.setBrush(QColor("#cd7a3e"));p.drawPolygon(QPolygonF{{2,-1},{5,-7},{9,1},{6,8}});
    p.restore();
}
static void body(QPainter& p,int stage,double tick,bool left){
    p.save();
    if(stage==4){
        p.setPen(Qt::NoPen);p.setBrush(QColor(69,33,104,180));
        for(int i=-3;i<=3;i++)p.drawEllipse(QPointF(i*11,15+sin(i+tick*8)*3),13.,9.);
    }
    Art::monster(p,{},MonsterKind::Boss,tick,left,stage);
    if(left)p.scale(-1,1);
    if(stage==1){
        for(int i=-2;i<=2;i++)stone(p,{i*10.,-34.+i*i*3},i?9:12);
    }else if(stage==2){
        p.setPen(QPen(QColor("#733b24"),5,Qt::SolidLine,Qt::RoundCap));p.drawLine(-33,13,-39,-26);
        for(int i=-2;i<=2;i++){
            p.save();p.translate(0,-25);p.rotate(i*35);
            p.setBrush(i%2?QColor("#5ad570"):QColor("#abeb5a"));p.setPen(QPen(QColor("#206147"),2));
            p.drawEllipse(QRectF(-7,-24,14,24));p.drawLine(0,-4,0,-15);p.restore();
        }
        Art::star(p,{-39,-28},11,QColor("#31c494"));Art::star(p,{-39,-28},7,QColor("#ffff95"));
    }else if(stage==3){
        for(int sign:{1,-1}){
            p.save();p.scale(sign,1);p.setBrush(QColor("#82faff"));p.setPen(QPen(QColor("#372264"),2));
            p.drawPolygon(QPolygonF{{8,-26},{23,-50},{23,-36},{32,-40},{19,-21}});
            p.restore();
        }
        Art::star(p,{0,-30},9,QColor("#fff48c"));
    }else{
        p.setPen(QPen(QColor("#8b431d"),2));p.setBrush(QColor("#ffc338"));
        p.drawPolygon(QPolygonF{{-22,-45},{-9,-36},{0,-52},{9,-36},{22,-45},{17,-25},{-17,-25}});
        Art::round(p,{-19,-30,38,7},3,QColor("#fff391"),QColor("#ad4c22"),1.5);
        Art::star(p,{0,-34},8,QColor("#fa3666"));
    }
    p.restore();
}
}
