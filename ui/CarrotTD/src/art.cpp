#include "art.h"
#include <QRandomGenerator>
#include <QImage>
#include <algorithm>
#include <cmath>

namespace Art {
void round(QPainter& p,QRectF r,qreal rad,QColor fill,QColor stroke,qreal width) {
    p.setBrush(fill); p.setPen(width>0?QPen(stroke,width):QPen(Qt::NoPen)); p.drawRoundedRect(r,rad,rad);
}
void label(QPainter& p,QRectF r,const QString& s,int px,QColor color,int weight,int align) {
    QFont f(QStringLiteral("Microsoft YaHei UI")); f.setPixelSize(px);
    f.setWeight(static_cast<QFont::Weight>(weight)); p.setFont(f); p.setPen(color); p.drawText(r,align,s);
}
static void oval(QPainter& p,QRectF r,const QBrush& color) {
    p.setPen(Qt::NoPen); p.setBrush(color); p.drawEllipse(r);
}
static QLinearGradient grad(qreal y,qreal end,QColor a,QColor b) {
    QLinearGradient g(0,y,0,end); g.setColorAt(0,a);g.setColorAt(1,b);return g;
}
static void shape(QPainter& p,const QPainterPath& path,const QBrush& fill,QColor stroke=Qt::transparent,qreal w=0) {
    p.setBrush(fill); p.setPen(w?QPen(stroke,w,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin):QPen(Qt::NoPen));
    p.drawPath(path);
}
void star(QPainter& p,QPointF c,qreal r,QColor fill) {
    QPolygonF s;
    for(int i=0;i<10;++i) {
        const auto a=(i*36-90)*0.01745329252;
        const auto d=r*(i%2?.47:1.);
        s<<c+QPointF(d*std::cos(a),d*std::sin(a));
    }
    p.setPen(Qt::NoPen);p.setBrush(fill);p.drawPolygon(s);
}
static void leaf(QPainter& p,QPointF c,qreal angle,qreal w,qreal h,QColor a,QColor b) {
    p.save();p.translate(c);p.rotate(angle);
    oval(p,{-w/2,-h,w,h},grad(-h,0,a,b));
    p.setPen(QPen(QColor(255,255,199,90),w*.085,Qt::SolidLine,Qt::RoundCap));
    p.drawLine(QPointF(0,-h*.25),QPointF(0,-h*.71));
    p.restore();
}
void carrot(QPainter& p,QPointF c,qreal s,qreal eaten,qreal flinch) {
    p.save();p.translate(c);p.scale(s,s);
    oval(p,{-51,33,102,18},QColor(104,70,42,58));
    oval(p,{-49,16,98,28},grad(16,44,QColor("#ffd98a"),QColor("#df9a4c")));
    oval(p,{-45,10,90,27},grad(10,37,QColor("#ffc3b9"),QColor("#e88691")));
    p.translate(std::sin(flinch*17)*flinch*4,flinch*3-eaten*1.5);
    p.scale(1+flinch*.07,1-flinch*.09);
    leaf(p,{-11,-22},-54,28,41,QColor("#a8e55d"),QColor("#4ea24d"));
    leaf(p,{11,-22},50,29,41,QColor("#a8e55d"),QColor("#4ea24d"));
    leaf(p,{0,-26},-8,31,48,QColor("#c2f06c"),QColor("#5cb94d"));
    if(eaten<.65)oval(p,{-43,-5,25,18},QColor("#f7a130"));
    if(eaten<.24)oval(p,{18,-5,25,18},QColor("#f7a130"));
    QPainterPath body(QPointF(0,-43));
    body.cubicTo(35,-43,44,-23,37,3);body.cubicTo(32,23,17,32,0,32);
    body.cubicTo(-17,32,-32,23,-37,3);body.cubicTo(-44,-23,-35,-43,0,-43);
    QRadialGradient glow(-11,-27,72);glow.setColorAt(0,QColor("#ffdf69"));
    glow.setColorAt(.5,QColor("#ffaf34"));glow.setColorAt(1,QColor("#ed7825"));
    if(eaten>0) {
        // Overlapping tooth marks advance across the lower half of the body.
        QPainterPath bite;
        bite.setFillRule(Qt::WindingFill);
        const qreal edge=28-eaten*39;
        for(int i=0;i<5;++i) {
            const qreal x=-32+i*19;
            bite.addEllipse(QPointF(x,edge+std::abs(x-15)*.23+17),16,18+(i%2)*3);
        }
        bite.addRect(-52,edge+19,104,72);
        const auto remaining=body.subtracted(bite);
        shape(p,remaining,glow,QColor("#dc8128"),1.3);
        p.setClipPath(remaining,Qt::IntersectClip);
        shape(p,bite.translated(0,-3.6),QColor("#ffd77b"));
    } else {
        shape(p,body,glow,QColor("#dc8128"),1.3);
    }
    for(int x:{-16,16}) {
        oval(p,{x-15.,-34,30,32},grad(-34,-2,Qt::white,QColor("#fff2d7")));
        if(flinch>.07) {
            p.setPen(QPen(QColor("#743d31"),2.5,Qt::SolidLine,Qt::RoundCap));
            p.drawLine(QPointF(x-5,-17),QPointF(x+5,-17));
        } else {
            oval(p,{x-7.,-27,17,19},grad(-27,-8,QColor("#74d6ff"),QColor("#2879c8")));
            oval(p,{x+1.,-25,6,6},Qt::white);
        }
        oval(p,{x-8.,3,15,8},QColor(246,112,93,155));
    }
    if(flinch>.07) {
        oval(p,{-5,-5,10,10},QColor("#ac4535"));
    } else {
        const qreal mouthY=-1-eaten*8;
        QPainterPath smile(QPointF(-7,mouthY));
        smile.quadTo(0,mouthY+2,7,mouthY);
        smile.cubicTo(7,mouthY+12,-7,mouthY+12,-7,mouthY);
        shape(p,smile,QColor("#ac4535"));
    }
    p.restore();
}
void carrotCrumbs(QPainter& p,QPointF c,int direction,qreal progress) {
    for(int i=0;i<8;++i) {
        const qreal x=direction*(8+(15+i*5)*progress);
        const qreal y=8+(-32+i*4)*progress+30*progress*progress;
        const qreal r=2+(i%3)*.8;
        QColor color(i%2?"#ffcf69":"#f68a34");
        color.setAlphaF(1-progress);
        oval(p,{c.x()+x-r,c.y()+y-r,r*2,r*2},color);
    }
}
void entrance(QPainter& p,QPointF c,qreal s) {
    p.save();p.translate(c);p.scale(s,s);
    oval(p,{-31,13,62,15},QColor(94,71,34,60));
    leaf(p,{-11,3},-59,13,30,QColor("#b9e960"),QColor("#4c9f59"));
    leaf(p,{-13,-1},-31,13,32,QColor("#c3ed6c"),QColor("#55a453"));
    oval(p,{-14,13,29,11},QColor("#874d49"));
    round(p,{-7,-33,14,48},6,QColor("#91564d"),QColor("#754340"),2);
    QPainterPath pennant(QPointF(-24,-18));pennant.quadTo(-12,-24,0,-19);
    pennant.quadTo(12,-14,24,-19);pennant.quadTo(21,1,26,14);
    pennant.quadTo(13,20,1,14);pennant.quadTo(-12,9,-25,15);pennant.quadTo(-20,-4,-24,-18);
    shape(p,pennant,grad(-20,19,QColor("#ffed83"),QColor("#ffc34d")),QColor("#dc8b37"),2);
    oval(p,{-9,-10,19,16},QColor("#eb9a38"));
    oval(p,{-5,-13,4,6},QColor("#eb9a38"));oval(p,{3,-13,4,6},QColor("#eb9a38"));
    oval(p,{-5,-6,3,4},QColor("#fff1a3"));oval(p,{3,-6,3,4},QColor("#fff1a3"));
    oval(p,{-12,-34,24,17},grad(-34,-17,QColor("#fa9d88"),QColor("#b75b59")));
    oval(p,{-8,-33,6,4},QColor("#ffceb0"));
    p.restore();
}
void portal(QPainter& p,QPointF c,int pair,bool exit,qreal pulse) {
    const QColor dark(pair?"#6b529a":"#306d7f"), light(pair?"#edbbff":"#a9fff1");
    const QColor mid(pair?"#b77de0":"#5ac7c6");
    round(p,{c.x()-26,c.y()-19,52,48},12,QColor(99,69,51,66));
    round(p,{c.x()-25,c.y()-25,50,48},11,dark,QColor("#fff1b9"),2);
    round(p,{c.x()-19,c.y()-19,38,36},8,mid);
    round(p,{c.x()-15,c.y()-15,30,28},7,dark);
    p.save();p.translate(c);p.rotate(pulse*35);
    p.setPen(QPen(light,2.5,Qt::SolidLine,Qt::RoundCap));p.setBrush(Qt::NoBrush);
    p.drawArc(QRectF(-11,-11,22,22),20*16,232*16);p.drawArc(QRectF(-6,-6,12,12),192*16,209*16);
    p.restore();
    oval(p,{c.x()+14,c.y()+9,16,16},light);
    label(p,{c.x()+14,c.y()+8,16,17},QString::number(pair+1),10,dark,800);
    p.setPen(QPen(light,1.8,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    const auto x=c.x()-17,y=c.y()+15;
    p.drawLine(QPointF(x,y),QPointF(x+10,y));
    const int tip=exit?10:0, tail=exit?6:4;
    p.drawPolyline(QPolygonF{QPointF(x+tail,y-3),QPointF(x+tip,y),QPointF(x+tail,y+3)});
}
void barrier(QPainter& p,QPointF c,bool open) {
    p.save();p.translate(c);
    round(p,{-33,-5,66,14},5,QColor(102,79,53,60));
    if(!open) {
        round(p,{-24,-9,48,16},4,QColor("#aa5944"),QColor("#874c3a"),1.5);
        p.save();p.setClipRect(QRectF(-24,-7,48,12));
        p.setPen(QPen(QColor("#ffd280"),5));
        for(int x=-30;x<26;x+=13)p.drawLine(QPointF(x,-8),QPointF(x+10,7));
        p.restore();
    }
    for(int x:{-26,26}) {
        if(open)round(p,{x-4.,-27,8,25},4,QColor("#d4aa65"),QColor("#956943"),1.5);
        round(p,{x-6.,-14,12,24},4,QColor("#895e40"),QColor("#ffdb8d"),1.5);
        oval(p,{x-3.5,-10,7,7},open?QColor("#a8ed76"):QColor("#ffa28a"));
    }
    p.restore();
}
void monster(QPainter& p,QPointF c,MonsterKind kind,qreal tick,bool left,int bossStage) {
    using K=MonsterKind;
    const QColor hues[]={QColor("#b88972"),QColor("#d577bc"),QColor("#6ad4ec"),
        QColor("#71aadd"),QColor("#ffc759"),QColor("#83899f"),QColor("#ed9c75")};
    static const QColor skins[]={QColor("#83899f"),QColor("#aa6742"),QColor("#429761"),QColor("#6053b9"),QColor("#532876")};
    const auto color=kind==K::Boss?skins[bossStage]:hues[static_cast<int>(kind)];
    const auto edge=color.darker(150);
    const bool wheels=kind==K::Runner || kind==K::Boss;
    p.save();p.translate(c);p.scale(monsterSpec(kind).scale,monsterSpec(kind).scale);
    oval(p,{-21,7,42,9},QColor(72,59,47,80));
    p.translate(0,-2-(.5-.5*std::cos(tick*20))*(wheels?1.2:3.2));
    if(left)p.scale(-1,1);
    for(int x:{-9,2}) {
        p.save();p.translate(x,-17);p.rotate(x==-9?-30:-13);
        round(p,{-4,-12,8,16},4,color.lighter(125),edge,1.1);
        p.restore();
    }
    QPainterPath body(QPointF(-19,1));
    body.cubicTo(-22,-13,-10,-23,4,-20);
    body.cubicTo(18,-19,22,-8,21,1);
    body.cubicTo(21,13,9,15,-3,15);
    body.cubicTo(-13,14,-19,10,-19,1);
    shape(p,body,grad(-20,14,color.lighter(133),color),edge,1.4);
    p.save();p.setClipPath(body);
    oval(p,{-13,-3,40,28},kind==K::Boss?QColor("#e6af53"):QColor("#fff0d9"));
    p.restore();
    if(kind==K::Tank) {
        round(p,{-15,-22,26,11},4,QColor("#ffc55c"),QColor("#997449"),1.4);
        oval(p,{-12,-21,20,4},QColor("#ffe7a3"));
    } else if(kind==K::Frost) {
        for(int x:{-13,-3,8}) {
            QPainterPath shard(QPointF(x-5,-17));
            shard.lineTo(x,-26);shard.lineTo(x+5,-18);shard.lineTo(x,-13);shard.closeSubpath();
            shape(p,shard,QColor("#baffff"),QColor("#388cb1"),1.1);
        }
    } else if(kind==K::Splitter) {
        for(auto point:{QPointF(-11,-19),QPointF(-2,-26)}) {
            round(p,{point.x()-6,point.y()-6,12,12},6,QColor("#ffbc83"),QColor("#9e6044"),1.1);
            oval(p,{point.x()-2,point.y()-2,3,4},QColor("#603a39"));
        }
    } else if(kind==K::Boss) {
        round(p,{-20,0,20,12},5,QColor("#d49b3e"),QColor("#855e3e"),1.3);
        p.setPen(QPen(QColor("#c5cddb"),2,Qt::SolidLine,Qt::RoundCap));
        p.drawLine(QPointF(-14,-11),QPointF(-9,-17));
    }
    if(wheels) {
        for(int x:{-11,12}) {
            const QColor tire=kind==K::Boss?QColor("#646a80"):QColor("#a7654e");
            round(p,{x-6.,7,12,12},6,tire,edge,1);
            p.save();p.translate(x,13);p.rotate(tick*380);
            p.setPen(QPen(QColor("#f8c681"),1.5));p.drawLine(-4,0,4,0);p.drawLine(0,-4,0,4);
            oval(p,{-2,-2,4,4},QColor("#fff4bc"));p.restore();
        }
    } else {
        const double stride=std::sin(tick*10)*3.6;
        oval(p,{-13+stride,9-2.5*qMax(0.,std::cos(tick*10)),10,7},QColor("#fff0d9"));
        oval(p,{9-stride,9+2.5*qMin(0.,std::cos(tick*10)),10,7},QColor("#fff0d9"));
    }
    for(int x:{1,13}) {
        round(p,{x-6.,-10,12,13},6,QColor("#fffaf0"),edge,1);
        oval(p,{x-1.,-7,5.5,6.5},kind==K::Frost?QColor("#388eb5"):QColor("#633e46"));
        oval(p,{qreal(x),-7,2,2},Qt::white);
    }
    oval(p,{6,4,5,4},QColor("#a75247"));
    p.restore();
}
static void grass(QPainter& p,QPointF c,qreal s) {
    p.save();p.translate(c);p.scale(s,s);
    p.setPen(QPen(QColor(73,130,74,120),1.5,Qt::SolidLine,Qt::RoundCap));
    QPainterPath path(QPointF(-5,1));path.quadTo(-6,-4,-9,-5);
    path.moveTo(0,1);path.quadTo(0,-5,3,-9);
    path.moveTo(4,1);path.quadTo(6,-3,9,-4);p.drawPath(path);p.restore();
}
static void flower(QPainter& p,QPointF c,qreal s,QColor color) {
    p.save();p.translate(c);p.scale(s,s);
    p.setPen(QPen(QColor("#528d58"),2,Qt::SolidLine,Qt::RoundCap));p.drawLine(QPointF(0,0),QPointF(-2,11));
    for(int i=0;i<5;++i) {
        const auto a=i*1.2566371;const auto x=std::cos(a)*4,y=std::sin(a)*4;
        oval(p,{x-3,y-3,6,6},color);
    }
    oval(p,{-2.5,-2.5,5,5},QColor("#f2be55"));p.restore();
}
static void bush(QPainter& p,QPointF c,qreal s) {
    p.save();p.translate(c);p.scale(s,s);
    oval(p,{-26,4,52,14},QColor(55,110,75,66));
    oval(p,{-26,-9,27,22},grad(-9,13,QColor("#9bd375"),QColor("#64aa66")));
    oval(p,{0,-10,26,23},grad(-10,13,QColor("#a2d979"),QColor("#64aa66")));
    oval(p,{-16,-20,32,32},grad(-20,12,QColor("#bbdf83"),QColor("#74b96b")));
    for(auto q:{QPointF(-14,2),QPointF(-4,-9),QPointF(15,0)}) oval(p,{q.x(),q.y(),4,4},QColor("#fff2a4"));
    p.restore();
}
static void bambooLeaf(QPainter& p,QPointF base,qreal angle,qreal size,QColor light,QColor dark) {
    p.save();p.translate(base);p.rotate(angle);p.scale(size,size);
    QPainterPath blade(QPointF(0,0));
    blade.cubicTo(-7,-20,8,-45,28,-50);
    blade.cubicTo(31,-25,21,-5,0,0);
    shape(p,blade,grad(-50,0,light,dark),dark.darker(125),1.3);
    p.setPen(QPen(light.lighter(113),1,Qt::SolidLine,Qt::RoundCap));
    p.drawLine(QPointF(4,-6),QPointF(21,-37));
    p.restore();
}
static void thicket(QPainter& p,QPointF c,qreal scale) {
    p.save();p.translate(c);p.scale(scale,scale);
    oval(p,{-26,3,52,12},QColor(7,88,77,85));
    const QColor leafTop("#91e578"),leafBottom("#259f83");
    for(qreal angle:{-86.,-59.,-34.,4.,44.})
        bambooLeaf(p,{0,6},angle,.68,leafTop,leafBottom);
    p.restore();
}
void bambooClearing(QPainter& p) {
    p.save();
    p.scale(1280.,960.);
    QRadialGradient light(QPointF(.50,.38),.55);
    light.setColorAt(0,QColor("#58dfb3"));
    light.setColorAt(.58,QColor("#33bf9f"));
    light.setColorAt(1,QColor("#136a68"));
    p.fillRect(QRectF(0,0,1,760./960),light);
    p.restore();
    QRandomGenerator rng(157);
    for(int i=0;i<115;++i) {
        const qreal x=rng.bounded(1280), y=rng.bounded(760);
        const qreal r=1+rng.generateDouble()*3;
        oval(p,{x,y,r*2,r*2},i%5?QColor(183,248,208,37):QColor(201,255,225,92));
    }
    for(int side:{-1,1}) {
        p.save();p.translate(side<0?0:1280,0);p.scale(side<0?1:-1,1);
        for(int i=0;i<3;++i) {
            p.save();p.translate(14+i*21,780);p.rotate(-12+i*7);
            const qreal h=840-i*94;
            QLinearGradient stem(-16,0,16,0);
            stem.setColorAt(0,QColor("#0b5458"));
            stem.setColorAt(.55,QColor("#217e79"));
            stem.setColorAt(1,QColor("#135f61"));
            round(p,{-18,-h,35,h},13,QColor("#0b5a5d"));
            p.setBrush(stem);p.setPen(Qt::NoPen);p.drawRoundedRect(QRectF(-15,-h,29,h),11,11);
            for(qreal y=-h+80;y<0;y+=122) {
                round(p,{-18,y,35,8},4,QColor("#226e69"));
                if(i==1)bambooLeaf(p,{8,y+10},48,1.27,QColor("#3a9e85"),QColor("#1b726f"));
            }
            p.restore();
        }
        thicket(p,{37,733},1.58);thicket(p,{89,763},1.18);
        p.restore();
    }
}
void grassBase(QPainter& p,QPointF c) {
    oval(p,{c.x()-24,c.y()+12,48,17},QColor(13,89,78,38));
    oval(p,{c.x()-19,c.y()+12,38,11},QColor(10,78,69,78));
    grass(p,c+QPointF(-20,20),.56);
    grass(p,c+QPointF(18,20),.5);
}

void obstacle(QPainter& p,QPointF c,ObstacleKind kind,int size) {
    p.save();
    p.translate(c);
    if(size==2)p.scale(1.78,1.78);
    grassBase(p,{});
    if(kind==ObstacleKind::SmallRock || kind==ObstacleKind::LargeRock) {
        QPainterPath rock(QPointF(-24,10));
        rock.quadTo(-25,-2,-17,-10);
        rock.lineTo(-9,-19);rock.lineTo(9,-21);rock.lineTo(21,-13);
        rock.quadTo(26,-6,24,11);
        rock.quadTo(7,24,-21,17);rock.closeSubpath();
        shape(p,rock,grad(-21,18,QColor("#c7d5ce"),QColor("#879f9b")),QColor("#667e79"),2);
        QPainterPath facet(QPointF(-19,5));
        facet.lineTo(-7,-16);facet.lineTo(10,-17);facet.lineTo(17,-10);
        facet.lineTo(1,-6);facet.closeSubpath();
        shape(p,facet,QColor("#dde8dc"));
        QPainterPath moss(QPointF(-16,-10));
        moss.quadTo(-17,-17,-7,-19);moss.quadTo(1,-24,12,-20);
        moss.quadTo(24,-17,17,-12);moss.quadTo(12,-8,8,-12);
        moss.quadTo(0,-5,-5,-10);moss.quadTo(-11,-6,-16,-10);
        shape(p,moss,grad(-22,-8,QColor("#b0ed84"),QColor("#48ae73")),QColor("#3f9068"),1.3);
    } else if(kind==ObstacleKind::Tree) {
        round(p,{-7,-5,14,26},4,QColor("#ad774c"),QColor("#81563f"),2);
        thicket(p,{0,0},1.03);
        oval(p,{-9,-21,6,6},QColor("#f8cf75"));
        oval(p,{11,-11,6,6},QColor("#f8cf75"));
    } else if(kind==ObstacleKind::Well) {
        round(p,{-21,-9,42,27},7,QColor("#b39e87"),QColor("#84715f"),1.5);
        oval(p,{-22,-13,44,17},QColor("#d9cbb0"));
        oval(p,{-16,-10,32,10},QColor("#4e9b9a"));
        oval(p,{-8,-8,14,3},QColor("#96e5d6"));
        for(int x:{-16,16})round(p,{x-2.,-25,4,24},2,QColor("#8c6247"));
        QPainterPath roof(QPointF(-24,-18));
        roof.lineTo(-13,-30);roof.lineTo(13,-30);roof.lineTo(24,-18);roof.closeSubpath();
        shape(p,roof,grad(-30,-18,QColor("#f3a480"),QColor("#ce755e")),QColor("#a95e50"),1.5);
    } else {
        for(int y:{-10,5})round(p,{-24.,qreal(y),48,8},3,QColor("#dfad72"),QColor("#a7774f"),1.5);
        for(int x:{-19,0,19}) {
            round(p,{x-4.5,-19,9,40},3,QColor("#f3c98a"),QColor("#a7774f"),1.5);
            oval(p,{x-1.5,-7,3,3},QColor("#9a6548"));
            oval(p,{x-1.5,8,3,3},QColor("#9a6548"));
        }
    }
    p.restore();
}

QPixmap towerSprite(const QString& resource) {
    QImage image(resource);
    if(image.isNull())return {};
    image=image.convertToFormat(QImage::Format_ARGB32);
    const int w=image.width(), h=image.height();
    QVector<uchar> mask(w*h,0);
    // The source icons sit on cream cards. Find the largest connected silhouette.
    for(int y=0;y<h;++y)for(int x=0;x<w;++x) {
        const auto px=image.pixel(x,y);
        if(qAlpha(px)>0 && (qRed(px)<222 || qGreen(px)<212 || qBlue(px)<177))
            mask[y*w+x]=1;
    }
    QVector<int> largest;
    for(int i=0;i<mask.size();++i) {
        if(mask[i]!=1)continue;
        QVector<int> component{i};
        mask[i]=0;
        for(int n=0;n<component.size();++n) {
            const int j=component[n],x=j%w,y=j/w;
            const int adjacent[]={x?j-1:-1,x+1<w?j+1:-1,y?j-w:-1,y+1<h?j+w:-1};
            for(int k:adjacent)if(k>=0 && mask[k]==1) {
                mask[k]=0;component.append(k);
            }
        }
        if(component.size()>largest.size())largest=std::move(component);
    }
    if(largest.isEmpty())return QPixmap::fromImage(image);
    QRect bounds;
    QVector<int> left(h,w),right(h,-1),top(w,h),bottom(w,-1);
    for(int i:largest) {
        const int x=i%w,y=i/w;
        mask[i]=1;
        bounds|=QRect(x,y,1,1);
        left[y]=std::min(left[y],x);right[y]=std::max(right[y],x);
        top[x]=std::min(top[x],y);bottom[x]=std::max(bottom[x],y);
    }
    // Preserve enclosed light highlights while leaving the gaps between blades transparent.
    for(int y=0;y<h;++y)for(int x=0;x<w;++x) {
        if(mask[y*w+x] || (x>left[y] && x<right[y] && y>top[x] && y<bottom[x]))continue;
        image.setPixel(x,y,0);
    }
    return QPixmap::fromImage(image.copy(bounds));
}

void gardenSky(QPainter& p) {
    p.fillRect(QRectF(0,0,1280,760),grad(0,760,QColor("#7dcbbd"),QColor("#f9e8b1")));
    QRadialGradient sun(905,160,250);
    sun.setColorAt(0,QColor("#fff4b0"));
    sun.setColorAt(1,QColor(255,244,176,0));
    oval(p,{655,-90,500,500},sun);
    oval(p,{841,97,128,128},QColor("#fff1ac"));
    for(const auto q:{QPointF(180,160),QPointF(1060,244),QPointF(666,98)}) {
        const QColor cloud(255,252,224,193);
        oval(p,{q.x()-66,q.y(),138,31},cloud);
        oval(p,{q.x()-37,q.y()-22,59,45},cloud);
        oval(p,{q.x()+5,q.y()-13,50,37},cloud);
    }
    QPainterPath hills(QPointF(0,447));
    hills.cubicTo(152,317,235,398,377,425);
    hills.cubicTo(573,470,624,335,812,355);
    hills.cubicTo(1017,378,1048,288,1280,388);
    hills.lineTo(1280,760);hills.lineTo(0,760);hills.closeSubpath();
    shape(p,hills,grad(335,620,QColor("#95bd7d"),QColor("#649b74")));
    QPainterPath meadow(QPointF(0,528));
    meadow.cubicTo(285,455,418,605,655,497);
    meadow.cubicTo(897,387,1060,558,1280,487);
    meadow.lineTo(1280,760);meadow.lineTo(0,760);meadow.closeSubpath();
    shape(p,meadow,grad(461,760,QColor("#bee293"),QColor("#73b576")));
    QPainterPath trail(QPointF(668,772));
    trail.cubicTo(525,682,682,627,842,589);
    trail.cubicTo(961,561,1064,547,1137,533);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor("#c69f6f"),94,Qt::SolidLine,Qt::RoundCap));
    p.drawPath(trail);
    p.setPen(QPen(QColor("#f4d6a1"),86,Qt::SolidLine,Qt::RoundCap));
    p.drawPath(trail);
    scenery(p,{25,577,1220,150},832,true);
    for(auto q:{QPointF(30,660),QPointF(130,686),QPointF(304,729),QPointF(974,690),
                QPointF(1113,669),QPointF(1230,688),QPointF(1190,482),QPointF(607,515)})
        bush(p,q,1.3);
    for(auto q:{QPointF(51,702),QPointF(184,724),QPointF(266,666),QPointF(987,723),
                QPointF(1082,695),QPointF(1170,735),QPointF(1234,604)})
        flower(p,q,1.6,QColor("#fff0b8"));
}
void scenery(QPainter& p,QRectF r,quint32 seed,bool rich) {
    QRandomGenerator rng(seed);
    const int count=rich?145:20;
    for(int i=0;i<count;++i) {
        QPointF q(r.x()+rng.generateDouble()*r.width(),r.y()+rng.generateDouble()*r.height());
        grass(p,q,.55+rng.generateDouble()*.4);
        if(i%7==0)flower(p,q+QPointF(10,-3),.8,i%2?QColor("#fff1c2"):QColor("#ffafaa"));
    }
}
void board(QPainter& p,const Level& level) {
    const QRectF island(63,129,1154,580);
    scenery(p,island.adjusted(12,12,-12,-12),722,true);
    const std::array<QPoint,10> flowerBeds{{
        {2,0},{8,0},{14,0},{0,4},{3,5},{7,5},{12,5},{16,5},{9,9},{14,9}
    }};
    for(const auto& cell:flowerBeds) {
        const auto c=Level::center(cell);
        flower(p,c+QPointF(-13,2),1.1,QColor("#f8efbc"));
        flower(p,c+QPointF(1,-9),1.25,QColor("#ffd4a8"));
        flower(p,c+QPointF(13,4),.96,QColor("#eac0df"));
    }
    for(auto q:{QPointF(186,153),QPointF(380,153),QPointF(844,153),QPointF(1102,153),
                QPointF(219,368),QPointF(444,318),QPointF(818,317),QPointF(966,324),
                QPointF(179,466),QPointF(445,449),QPointF(536,449),QPointF(1041,522),
                QPointF(188,678),QPointF(435,677),QPointF(872,677),QPointF(1085,675)})
        thicket(p,q,.81);
    QPainterPathStroker roadBrush;
    roadBrush.setWidth(49);
    roadBrush.setCapStyle(Qt::RoundCap);
    roadBrush.setJoinStyle(Qt::RoundJoin);
    QPainterPath road;
    for(const auto& lane:level.roads)road=road.united(roadBrush.createStroke(lane));
    shape(p,road.translated(0,5),QColor(10,80,65,100));
    shape(p,road,grad(190,650,QColor("#ffe6ac"),QColor("#ffdaa2")),QColor("#1d9c82"),3);
    const auto rim=road.translated(0,2).intersected(road);
    p.save();p.setClipPath(road);
    shape(p,rim,Qt::NoBrush,QColor(255,244,204,150),2);
    p.restore();
    QRandomGenerator sand(327);
    QPainterPathStroker fill;fill.setWidth(31);fill.setCapStyle(Qt::RoundCap);
    QPainterPath inner;for(const auto& lane:level.roads)inner=inner.united(fill.createStroke(lane));
    for(int i=0;i<1000;++i) {
        QPointF q(island.x()+sand.generateDouble()*island.width(),island.y()+sand.generateDouble()*island.height());
        if(!inner.contains(q))continue;
        const qreal size=i%9==0?7+sand.bounded(5):2+sand.bounded(4);
        oval(p,{q.x(),q.y(),size,size*.73},i%4?QColor("#e9bc83"):QColor("#fff0c5"));
    }
}
}

