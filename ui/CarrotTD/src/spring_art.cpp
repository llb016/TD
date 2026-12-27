#include "cannon.h"
#include "spring_art.h"
#include "art.h"
#include <QHash>
#include <QRandomGenerator>

namespace {
QLinearGradient down(qreal top,qreal bottom,const QColor& light,const QColor& dark) {
    QLinearGradient gradient(0,top,0,bottom);
    gradient.setColorAt(0,light);
    gradient.setColorAt(1,dark);
    return gradient;
}

void oval(QPainter& painter,const QRectF& rect,const QBrush& brush) {
    painter.setPen(Qt::NoPen);
    painter.setBrush(brush);
    painter.drawEllipse(rect);
}

void leaves(QPainter& painter,QPointF start,bool right) {
    painter.save();
    painter.translate(start);
    if(right)painter.scale(-1,1);
    painter.rotate(-28);
    oval(painter,{-13,-6,21,9},down(-6,3,QColor("#c7ee59"),QColor("#6ca625")));
    painter.rotate(57);
    oval(painter,{-11,-3,19,8},down(-3,5,QColor("#b5e340"),QColor("#64991e")));
    painter.restore();
}

QPixmap trimmedSprite(const QImage& source) {
    const auto image=source.convertToFormat(QImage::Format_ARGB32);
    QRect occupied;
    for(int y=0;y<image.height();++y){
        const auto row=reinterpret_cast<const QRgb*>(image.constScanLine(y));
        for(int x=0;x<image.width();++x)
            if(qAlpha(row[x])>24)occupied|=QRect(x,y,1,1);
    }
    if(occupied.isEmpty())return {};
    return QPixmap::fromImage(image.copy(occupied.adjusted(-4,-4,4,4).intersected(image.rect())));
}

std::array<QPixmap,4> quadrants(const QImage& sheet,bool sprites) {
    std::array<QPixmap,4> result;
    const QSize half(sheet.width()/2,sheet.height()/2);
    for(int i=0;i<int(result.size());++i){
        const QRect cell(QPoint((i%2)*half.width(),(i/2)*half.height()),half);
        const auto part=sheet.copy(cell.adjusted(3,3,-3,-3));
        result[i]=sprites?trimmedSprite(part):QPixmap::fromImage(part);
    }
    return result;
}

enum LakeSurface { Water, Stone, Sand, Wood };
const QPixmap& material(LakeSurface surface) {
    static const auto sheet=quadrants(QImage(":/spring/wings-materials.png"),false);
    return sheet[surface];
}

const std::array<QPixmap,4>& lakeProps() {
    static const auto sheet=quadrants(QImage(":/spring/wings-props.png"),true);
    return sheet;
}

const QPixmap& mirroredMaterial(LakeSurface surface) {
    static const auto tiles=[]{
        std::array<QPixmap,3> result;
        for(auto type:{Water,Stone,Sand}){
            const auto& source=material(type);
            if(source.isNull())continue;
            auto& tile=result[type];
            tile=QPixmap(source.size()*2);
            tile.fill(Qt::transparent);
            QPainter painter(&tile);
            for(qreal y:{1.,-1.}){
                for(qreal x:{1.,-1.}){
                    painter.save();
                    painter.translate(x<0?tile.width():0,y<0?tile.height():0);
                    painter.scale(x,y);
                    painter.drawPixmap(0,0,source);
                    painter.restore();
                }
            }
        }
        return result;
    }();
    return tiles[surface];
}

QBrush texture(const QPixmap& source,qreal width,qreal height) {
    QBrush brush(source);
    if(!source.isNull())
        brush.setTransform(QTransform::fromScale(width/source.width(),height/source.height()));
    return brush;
}

void texturedFace(QPainter& painter,const QPainterPath& path,const QPixmap& pixmap,
                  QSizeF tile,qreal opacity) {
    if(pixmap.isNull())return;
    painter.save();
    painter.setPen(Qt::NoPen);
    painter.setBrush(texture(pixmap,tile.width(),tile.height()));
    painter.setOpacity(opacity);
    painter.drawPath(path);
    painter.restore();
}

QPainterPath shoreline(const QRectF& shore,bool bottom) {
    QPainterPath path(QPointF(.044,.02));
    path.cubicTo(.15,-.03,.18,.05,.28,.025);
    path.cubicTo(.41,-.02,.52,.045,.66,.025);
    path.cubicTo(.81,.005,.83,.06,.946,.028);
    path.cubicTo(.995,.02,1.008,.47,.99,.67);
    path.cubicTo(.972,.87,.951,.92,.926,.92);
    path.cubicTo(.79,.955,.69,.914,.54,.955);
    path.cubicTo(.42,.98,.31,.92,.17,.953);
    path.cubicTo(.10,.98,.03,.91,.014,.72);
    path.cubicTo(-.01,.51,-.005,.10,.044,.02);
    path.closeSubpath();
    const QTransform place(shore.width(),0,0,bottom?-shore.height():shore.height(),
                           shore.left(),bottom?shore.bottom():shore.top());
    return place.map(path);
}

// A translated cutout isolates the lit edge without drawing lines across shared routes.
void bevelLight(QPainter& painter,QSize size,const QPainterPath& face,qreal height,QColor light) {
    QImage edge(size,QImage::Format_ARGB32_Premultiplied);
    edge.fill(Qt::transparent);
    QPainter mask(&edge);
    mask.setRenderHint(QPainter::Antialiasing);
    mask.fillPath(face,light);
    mask.setCompositionMode(QPainter::CompositionMode_DestinationOut);
    mask.fillPath(face.translated(0,height),Qt::black);
    mask.end();
    painter.drawImage(0,0,edge);
}

void stoneRoad(QPainter& painter,QSize size,const QPainterPath& road,bool overWater) {
    const QColor shadow=overWater?QColor(13,100,120,154):QColor(82,90,24,133);
    painter.setPen(QPen(overWater?QColor(5,93,111,96):shadow,overWater?10:7,
                        Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    painter.setBrush(shadow);
    painter.drawPath(road.translated(0,8));
    painter.setPen(QPen(QColor("#a85d28"),2,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    painter.setBrush(down(2,size.height(),QColor("#e6a448"),QColor("#b47134")));
    painter.drawPath(road.translated(0,6));
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor("#ffda91"));
    painter.drawPath(road);
    texturedFace(painter,road,mirroredMaterial(Stone),{374,318},overWater?.76:.60);
    bevelLight(painter,size,road,2.1,QColor(255,246,190,230));
    bevelLight(painter,size,road,-2.1,QColor(255,202,112,217));
}

void lake(QPainter& painter,QSize size,const QPainterPath& road) {
    const QRectF bounds{QPointF(),QSizeF(size)};
    const QRectF roads=road.boundingRect();
    SpringArt::water(painter,bounds,size.height());
    const qreal left=roads.left()-34;
    const qreal width=roads.width()+68;
    const QRectF upper(left,8,width,roads.top()+34-8);
    const QRectF lower(left,roads.bottom()-39,width,bounds.bottom()-4-(roads.bottom()-39));
    for(const auto& shore:{shoreline(upper,false),shoreline(lower,true)}){
        painter.setPen(QPen(QColor(159,245,238,104),10,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        painter.setBrush(Qt::NoBrush);
        painter.drawPath(shore.translated(0,3));
        painter.setPen(QPen(QColor(38,113,128,135),4,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        painter.setBrush(QColor("#b78051"));
        painter.drawPath(shore.translated(0,6));
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor("#ffe9b9"));
        painter.drawPath(shore);
        texturedFace(painter,shore,mirroredMaterial(Sand),{1050,558},.58);
        bevelLight(painter,size,shore,3,QColor(255,248,219,237));
        bevelLight(painter,size,shore,-3,QColor(255,211,152,240));
    }

    stoneRoad(painter,size,road,true);

    const auto& pads=lakeProps()[3];
    for(qreal x:{left+30,left+width-34}){
        for(qreal y:{roads.top()+99,roads.bottom()-104}){
            const auto fit=QSizeF(pads.size()).scaled(QSizeF(44,29),Qt::KeepAspectRatio);
            if(!pads.isNull())
                painter.drawPixmap(QRectF(QPointF(x-fit.width()/2,y),fit),pads,pads.rect());
        }
    }
}
}

namespace SpringArt {
void water(QPainter& painter,const QRectF& bounds,qreal boardHeight) {
    painter.save();
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.fillRect(bounds,down(0,boardHeight,QColor("#0b9cbb"),QColor("#1285b3")));
    if(!mirroredMaterial(Water).isNull()){
        painter.setOpacity(.86);
        painter.fillRect(bounds,texture(mirroredMaterial(Water),1230,1000));
    }
    painter.restore();
}

QPixmap board(QSize size,const QPainterPath& road,Terrain terrain) {
    QPixmap result(size);
    result.fill(QColor("#9ac744"));
    QPainter painter(&result);
    painter.setRenderHints(QPainter::Antialiasing|QPainter::SmoothPixmapTransform);
    if(terrain==Terrain::Lake){
        lake(painter,size,road);
        painter.end();
        return result;
    }
    if(terrain==Terrain::Creek || terrain==Terrain::Cloud){
        const QPixmap valley(terrain==Terrain::Cloud?":/spring/cloud.png":":/spring/creek-valley.png");
        if(!valley.isNull())painter.drawPixmap(result.rect(),valley,valley.rect());
        stoneRoad(painter,size,road,false);
        painter.end();
        return result;
    }
    const QPixmap meadow(":/spring/meadow.png");
    if(!meadow.isNull())painter.drawPixmap(result.rect(),meadow,meadow.rect());

    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(87,95,32,62));
    painter.drawPath(road.translated(0,5));
    painter.setPen(QPen(QColor("#d1a556"),2.3));
    painter.setBrush(down(80,size.height()-90,QColor("#ffe6a6"),QColor("#f9cc81")));
    painter.drawPath(road);

    painter.save();
    painter.setClipPath(road);
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(QColor(255,250,213,160),2));
    painter.drawPath(road.translated(0,2));
    QRandomGenerator random(2193);
    const QRect boundaries=road.boundingRect().toAlignedRect();
    for(int y=boundaries.top();y<boundaries.bottom()+22;y+=22) {
        for(int x=boundaries.left()-34;x<boundaries.right()+34;x+=38) {
            const QPointF center(x+(y/22%2)*19+random.bounded(7),y+random.bounded(5));
            if(!road.contains(center))continue;
            const qreal width=24+random.bounded(17);
            const qreal height=13+random.bounded(9);
            const QRectF stone(-width/2,-height/2,width,height);
            painter.setPen(QPen(QColor(255,245,211,124),.9));
            const int alpha=19+random.bounded(33);
            painter.setBrush(random.bounded(2)?QColor(255,249,222,alpha):QColor(222,160,69,alpha));
            painter.save();
            painter.translate(center);
            painter.rotate(random.bounded(15)-7);
            painter.drawRoundedRect(stone,8,8);
            painter.restore();
        }
    }
    painter.restore();
    painter.end();
    return result;
}

void gate(QPainter& painter,QPointF center,int pair,bool textured) {
    if(textured){
        const auto& sprite=lakeProps()[qBound(0,pair+1,2)];
        if(!sprite.isNull()){
            painter.save();
            painter.setRenderHint(QPainter::SmoothPixmapTransform);
            const auto fit=QSizeF(sprite.size()).scaled(QSizeF(82,76),Qt::KeepAspectRatio);
            oval(painter,{center.x()-33,center.y()+7,66,19},QColor(123,70,21,76));
            painter.drawPixmap(QRectF(center+QPointF(-fit.width()/2,18-fit.height()),fit),sprite,sprite.rect());
            painter.restore();
            return;
        }
    }
    painter.save();
    painter.translate(center);
    oval(painter,{-32,7,64,15},QColor(64,67,28,74));
    QPainterPath shell(QPointF(-27,13));
    shell.lineTo(-27,-5);
    shell.cubicTo(-27,-20,-15,-35,0,-35);
    shell.cubicTo(15,-35,27,-20,27,-5);
    shell.lineTo(27,13);
    shell.quadTo(0,19,-27,13);
    painter.setPen(QPen(QColor("#ab8d70"),1.45));
    painter.setBrush(down(-36,17,QColor("#fff3d5"),QColor("#c5a383")));
    painter.drawPath(shell);
    painter.setPen(QPen(QColor("#b39879"),1.2,Qt::SolidLine,Qt::RoundCap));
    painter.drawLine(QPointF(0,-34),QPointF(0,-25));
    for(int side:{-1,1}){
        painter.drawLine(QPointF(side*17,-28),QPointF(side*12,-21));
        painter.drawLine(QPointF(side*25,-16),QPointF(side*17,-12));
        painter.drawLine(QPointF(side*27,-3),QPointF(side*18,-3));
    }

    QPainterPath opening(QPointF(-17,9));
    opening.lineTo(-17,-5);
    opening.cubicTo(-17,-16,-9,-25,0,-25);
    opening.cubicTo(9,-25,17,-16,17,-5);
    opening.lineTo(17,9);
    opening.quadTo(0,15,-17,9);
    const bool purple=pair>0;
    QRadialGradient glow(QPointF(0,pair<0?8:-5),21);
    glow.setColorAt(0,QColor(pair<0?"#fff4a5":purple?"#f9ddff":"#b8fff3"));
    glow.setColorAt(.56,QColor(pair<0?"#ffc04c":purple?"#b974ec":"#3bd8c1"));
    glow.setColorAt(1,QColor(pair<0?"#a85a22":purple?"#8346b2":"#178681"));
    painter.setBrush(glow);
    painter.setPen(QPen(QColor(pair<0?"#b07339":purple?"#9356ba":"#208d86"),1.3));
    painter.drawPath(opening);
    if(pair>=0){
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(QColor(purple?"#ffe5ff":"#c7fff6"),1.7,Qt::SolidLine,Qt::RoundCap));
        painter.drawArc(QRectF(-12,-16,24,23),30*16,252*16);
        painter.drawArc(QRectF(-6,-10,12,11),-115*16,235*16);
    }
    leaves(painter,{-21,13},false);
    leaves(painter,{21,13},true);
    painter.restore();
}

void wing(QPainter& painter,const QRectF& deck,QPointF pivot) {
    painter.save();
    const QPointF joint(pivot.x()<deck.center().x()?deck.left()+4:deck.right()-4,deck.center().y());
    painter.setPen(QPen(QColor(9,88,113,156),14,Qt::SolidLine,Qt::RoundCap));
    painter.drawLine(pivot+QPointF(0,5),joint+QPointF(0,5));
    painter.setPen(QPen(QColor("#455e6e"),12,Qt::SolidLine,Qt::RoundCap));
    painter.drawLine(pivot,joint);
    painter.setPen(QPen(QColor("#9cbbc5"),8,Qt::SolidLine,Qt::RoundCap));
    painter.drawLine(pivot,joint);
    painter.setPen(QPen(QColor("#edf3ee"),2.7,Qt::SolidLine,Qt::RoundCap));
    painter.drawLine(pivot-QPointF(0,2),joint-QPointF(0,2));

    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(8,104,127,137));
    painter.drawRoundedRect(deck.adjusted(-3,1,3,4).translated(0,7),18,18);
    painter.setPen(QPen(QColor("#146080"),2));
    painter.setBrush(down(deck.top(),deck.bottom()+7,QColor("#3e9fba"),QColor("#195b83")));
    painter.drawRoundedRect(deck.translated(0,6),14,14);
    painter.setPen(QPen(QColor("#246f8d"),1.9));
    painter.setBrush(down(deck.top(),deck.bottom(),QColor("#b4f7f4"),QColor("#289ec1")));
    painter.drawRoundedRect(deck,14,14);
    painter.setPen(QPen(QColor("#d2fff8"),1.4,Qt::SolidLine,Qt::RoundCap));
    painter.drawLine(deck.topLeft()+QPointF(13,2),deck.topRight()+QPointF(-13,2));
    const QRectF wood=deck.adjusted(7,6,-7,-7);
    QPainterPath surface;
    surface.addRoundedRect(wood,8,8);
    painter.fillPath(surface,down(wood.top(),wood.bottom(),QColor("#ffdb7c"),QColor("#f0ad4b")));
    const auto& grain=material(Wood);
    if(!grain.isNull()){
        painter.save();
        painter.setClipPath(surface);
        painter.setOpacity(.77);
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        const QRectF sample(0,grain.height()*.24,grain.width(),grain.height()*.28);
        painter.drawPixmap(wood,grain,sample);
        painter.restore();
    }
    painter.setPen(QPen(QColor("#a66423"),1.45));
    painter.setBrush(Qt::NoBrush);
    painter.drawPath(surface);
    painter.setPen(QPen(QColor(152,79,24,148),1.4));
    painter.drawLine(wood.topLeft()+QPointF(3,wood.height()*.52),wood.topRight()+QPointF(-3,wood.height()*.52));
    painter.setPen(QPen(QColor(255,238,155,222),1.2));
    painter.drawLine(wood.topLeft()+QPointF(4,wood.height()*.52+1.5),wood.topRight()+QPointF(-4,wood.height()*.52+1.5));
    for(qreal x:{wood.left()+2,wood.right()-2}){
        for(qreal y:{wood.top()+2,wood.bottom()-2}){
            oval(painter,{x-5,y-4,10,10},QColor("#996423"));
            oval(painter,{x-4,y-5,8,9},down(y-5,y+4,QColor("#fff3a8"),QColor("#d59a32")));
            oval(painter,{x-2.5,y-4,4.5,2.8},QColor("#fffbce"));
        }
    }
    oval(painter,{joint.x()-6,joint.y()-5,12,12},QColor("#9c6927"));
    oval(painter,{joint.x()-5,joint.y()-6,10,10},down(joint.y()-6,joint.y()+4,QColor("#fff2a3"),QColor("#dd9b2b")));
    painter.restore();
}

void pivot(QPainter& painter,QPointF center) {
    painter.save();
    painter.translate(center);
    oval(painter,{-34,-25,68,63},QColor(95,53,24,130));
    oval(painter,{-32,-26,64,62},down(-26,36,QColor("#e4a549"),QColor("#89501e")));
    painter.setPen(QPen(QColor("#9a5a20"),1.8));
    painter.setBrush(down(-30,30,QColor("#fff2a0"),QColor("#dd8b25")));
    painter.drawEllipse(QPointF(),31,31);
    painter.setPen(QPen(QColor("#aa6521"),1.6));
    painter.setBrush(down(-25,25,QColor("#40b6bd"),QColor("#277b86")));
    painter.drawEllipse(QPointF(),25,25);
    painter.setPen(QPen(QColor("#ffdb78"),2.6));
    painter.setBrush(down(-22,22,QColor("#ffdd70"),QColor("#d98b24")));
    painter.drawEllipse(QPointF(),21,21);
    painter.setPen(QPen(QColor("#fff3c1"),2.2,Qt::SolidLine,Qt::RoundCap));
    painter.setBrush(Qt::NoBrush);
    painter.drawArc(QRectF(-28,-28,56,56),207*16,64*16);
    painter.drawLine(QPointF(0,28),QPointF(-4,24));
    painter.drawLine(QPointF(0,28),QPointF(-4,31));
    painter.restore();
}

void battleBar(QPainter& painter,const QRectF& bounds,Terrain terrain) {
    painter.save();
    painter.setRenderHints(QPainter::Antialiasing|QPainter::SmoothPixmapTransform);
    if(terrain==Terrain::Lake)water(painter,bounds,668);
    else painter.fillRect(bounds,down(bounds.top(),bounds.bottom(),QColor("#8fbb38"),QColor("#6b9d2e")));
    const QRectF frame=bounds.adjusted(12,5,-12,-7);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(89,56,24,104));
    painter.drawRoundedRect(frame.translated(0,5),21,21);
    painter.setPen(QPen(QColor("#97501b"),1.5));
    auto rim=down(frame.top(),frame.bottom(),QColor("#ffe39a"),QColor("#af631d"));
    rim.setColorAt(.16,QColor("#d88826"));
    rim.setColorAt(.79,QColor("#ffbc5a"));
    painter.setBrush(rim);
    painter.drawRoundedRect(frame,21,21);
    const QRectF inside=frame.adjusted(5,5,-5,-6);
    QPainterPath surface;
    surface.addRoundedRect(inside,16,16);
    painter.fillPath(surface,down(inside.top(),inside.bottom(),QColor("#fff5ce"),QColor("#ffdb94")));
    texturedFace(painter,surface,mirroredMaterial(Sand),{1050,558},.26);
    painter.setPen(QPen(QColor("#ffefbb"),1.3));
    painter.setBrush(Qt::NoBrush);
    painter.drawPath(surface);
    painter.restore();
}

void battleTitle(QPainter& painter,const QRectF& bounds,const QString& title) {
    painter.save();
    painter.setRenderHints(QPainter::Antialiasing|QPainter::SmoothPixmapTransform);
    const auto panel=bounds.adjusted(18,0,-18,-2);
    QPainterPath surface;
    surface.addRoundedRect(panel.adjusted(0,1,0,-3),15,15);
    painter.fillPath(surface.translated(0,3),QColor("#8c4a19"));
    painter.setPen(QPen(QColor("#9f5517"),1.4));
    painter.setBrush(down(panel.top(),panel.bottom(),QColor("#ffcf64"),QColor("#ae5513")));
    painter.drawPath(surface);
    texturedFace(painter,surface,material(Wood),{460,102},.33);
    painter.setPen(QPen(QColor("#ffd478"),1.3,Qt::SolidLine,Qt::RoundCap));
    painter.drawLine(panel.topLeft()+QPointF(21,2.5),panel.topRight()+QPointF(-21,2.5));
    for(bool right:{false,true}){
        const QPointF base(right?panel.right():panel.left(),panel.bottom()-6);
        painter.save();
        painter.translate(base);
        painter.rotate(right?28:-28);
        painter.scale(1.15,1.2);
        leaves(painter,{0,-8},right);
        painter.restore();
        for(qreal dx:{-3.5,3.5})
            oval(painter,{base.x()+dx-3,base.y()-4,6,7},QColor("#fff3bd"));
        oval(painter,{base.x()-2.4,base.y()-3,4.8,4.8},QColor("#ed9c30"));
    }
    QFont font(QStringLiteral("Microsoft YaHei UI"));
    font.setWeight(QFont::Black);
    font.setPixelSize(24);
    QPainterPath glyphs;
    glyphs.addText(0,0,font,title);
    glyphs.translate(bounds.center()-glyphs.boundingRect().center()-QPointF(0,1.8));
    painter.fillPath(glyphs.translated(0,2.2),QColor("#85400e"));
    painter.setPen(QPen(QColor("#9c4d13"),.9,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    painter.setBrush(down(glyphs.boundingRect().top(),glyphs.boundingRect().bottom(),
                          QColor("#fff9d3"),QColor("#ffd352")));
    painter.drawPath(glyphs);
    painter.restore();
}

void battleStats(QPainter& painter,const QRectF& bounds,const QString& gold,const QString& health,const QString& wave) {
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    QFont font(QStringLiteral("Microsoft YaHei UI"));
    font.setPixelSize(20);
    font.setWeight(QFont::Bold);
    painter.setFont(font);
    const QString values[]{gold,health,wave};
    constexpr qreal iconWidth=28,textGap=7,groupGap=14;
    const QFontMetricsF metrics(font);
    qreal width=2*groupGap+3*(iconWidth+textGap);
    for(const auto& value:values)width+=metrics.horizontalAdvance(value);
    const auto scale=qMin(1.,(bounds.width()-8)/qMax(1.,width));
    painter.translate(bounds.left()+4,bounds.center().y());
    painter.scale(scale,scale);

    oval(painter,{1,-13,26,28},down(-13,15,QColor("#fff099"),QColor("#ad5d14")));
    oval(painter,{4,-11,20,22},down(-11,11,QColor("#ffca52"),QColor("#e59125")));
    Art::star(painter,{14,0},6,QColor("#fff5b3"));
    qreal x=iconWidth+textGap+metrics.horizontalAdvance(gold)+groupGap;
    painter.save();
    painter.translate(x+14,0);
    painter.rotate(24);
    oval(painter,{-8,-8,16,21},down(-8,13,QColor("#ffc85a"),QColor("#e97920")));
    leaves(painter,{-2,-8},false);
    painter.restore();

    x+=iconWidth+textGap+metrics.horizontalAdvance(health)+groupGap;
    const QPainterPath waveShape=[x]{
        QPainterPath curve(QPointF(x+1,8));
        curve.cubicTo(x+6,9,x+9,2,x+12,-4);
        curve.cubicTo(x+18,-16,x+30,-10,x+25,-3);
        curve.cubicTo(x+24,0,x+19,-4,x+20,1);
        curve.cubicTo(x+21,8,x+15,9,x+11,9);
        curve.closeSubpath();
        return curve;
    }();
    painter.setPen(QPen(QColor("#fff1bb"),1.7,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    painter.setBrush(down(-11,10,QColor("#b4f2ee"),QColor("#319fbe")));
    painter.drawPath(waveShape);

    x=0;
    for(const auto& value:values){
        const QPointF base(x+iconWidth+textGap,(metrics.ascent()-metrics.descent())/2);
        painter.setPen(QColor("#fff6d4"));
        painter.drawText(base+QPointF(0,1.5),value);
        painter.setPen(QColor("#713a18"));
        painter.drawText(base,value);
        x+=iconWidth+textGap+metrics.horizontalAdvance(value)+groupGap;
    }
    painter.restore();
}

void goal(QPainter& painter,QPointF center) {
    static const QPixmap carrot=trimmedSprite(QImage(":/spring/carrot.png"));
    if(carrot.isNull()){
        Art::carrot(painter,center-QPointF(0,9),.65);
        return;
    }
    const auto size=QSizeF(carrot.size()).scaled(QSizeF(76,91),Qt::KeepAspectRatio);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    oval(painter,{center.x()-30,center.y()+14,60,13},QColor(96,67,27,62));
    painter.drawPixmap(QRectF(center+QPointF(-size.width()/2,21-size.height()),size),
                       carrot,carrot.rect());
    painter.setPen(QPen(QColor("#ffde49"),4,Qt::SolidLine,Qt::RoundCap));
    const QPointF shine=center+QPointF(-size.width()/2-7,17-size.height());
    painter.drawLine(shine,shine+QPointF(-4,-6));
    painter.drawLine(shine+QPointF(-6,7),shine+QPointF(-12,5));
}

void enemy(QPainter& painter,QPointF center,bool runner,qreal health) {
    painter.save();
    painter.translate(center);
    const QColor light(runner?"#da9aec":"#ff9bb1");
    const QColor dark(runner?"#a759d0":"#eb5688");
    oval(painter,{-18,10,36,10},QColor(95,63,46,61));
    for(int x:{-7,7})oval(painter,{x-3.8,-19,7.6,9},down(-19,-10,light,dark));
    oval(painter,{-16,-13,32,30},down(-13,17,light,dark));
    oval(painter,{-8,-10,18,18},down(-10,8,QColor("#ffffff"),QColor("#f9eafa")));
    oval(painter,{-1,-7,10,11},QColor(runner?"#753894":"#a83865"));
    oval(painter,{1,-6,4,4},Qt::white);
    oval(painter,{-2,9,6,2.6},QColor("#813455"));
    Art::round(painter,{-16,-30,32,6},3,QColor("#526534"),QColor("#fff3cb"),1);
    if(health>0)Art::round(painter,{-14.5,-28.8,29*qBound(0.,health,1.),3.6},1.5,QColor("#b5e44d"));
    painter.restore();
}

void obstacle(QPainter& painter,QPointF center,ObstacleKind kind,int size) {
    static const auto props=[]{
        const QImage sheet(":/spring/props.png");
        std::array<QPixmap,4> result;
        if(sheet.isNull())return result;
        const int width=sheet.width()/2;
        const int height=sheet.height()/2;
        for(int i=0;i<4;++i)
            result[i]=trimmedSprite(sheet.copy((i%2)*width,(i/2)*height,width,height));
        return result;
    }();
    int index;
    QSizeF limit;
    switch(kind){
    case ObstacleKind::Tree: index=0;limit={109,102};break;
    case ObstacleKind::LargeRock: index=1;limit={105,75};break;
    case ObstacleKind::SmallRock: index=1;limit={51,41};break;
    case ObstacleKind::Well: index=2;limit={54,46};break;
    case ObstacleKind::Fence: index=3;limit={53,40};break;
    }
    const auto& sprite=props[index];
    if(sprite.isNull()){
        Art::obstacle(painter,center,kind,size);
        return;
    }
    const auto fit=QSizeF(sprite.size()).scaled(limit,Qt::KeepAspectRatio);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.drawPixmap(QRectF(center+QPointF(-fit.width()/2,(size==2?26:15)-fit.height()),fit),
                       sprite,sprite.rect());
}

void tower(QPainter& painter,QPointF center,const QString& type,const QString& icon,int level,double angle,double kick) {
    painter.save();
    painter.translate(center);
    oval(painter,{-25,10,50,17},QColor(45,61,23,65));
    oval(painter,{-23,4,46,18},down(4,22,QColor("#eada9f"),QColor("#a48c60")));
    oval(painter,{-22,0,44,17},down(0,17,QColor("#fff3bf"),QColor("#c5a973")));
    if(icon.startsWith(":/")){
        static QHash<QString,QPixmap> sprites;
        QString resource=icon;
        if(type=="bomb"){
            resource+=QString::number(level);
            if(!sprites.contains(resource))sprites.insert(resource,gardenCannon(level));
        }
        resource.replace("-1.png",QStringLiteral("-%1.png").arg(level));
        if(!sprites.contains(resource))sprites.insert(resource,Art::towerSprite(resource));
        const auto& sprite=sprites[resource];
        if(!sprite.isNull()){
            const auto size=QSizeF(sprite.size()).scaled(QSizeF(49,49),Qt::KeepAspectRatio);
            painter.setRenderHint(QPainter::SmoothPixmapTransform);
            painter.save();
            painter.rotate(angle);
            painter.translate(0,4*kick);
            if(type!="bomb"){
                painter.setPen(QPen(QColor("#694624"),1.7));
                painter.setBrush(QColor("#ffdf6a"));
                painter.drawPolygon(QPolygonF{{-6,-20},{0,-30},{6,-20}});
            }
            painter.rotate(type=="moon"?45:0);
            painter.drawPixmap(QRectF(QPointF(-size.width()/2,-size.height()/2),size),sprite,sprite.rect());
            painter.restore();
        }
    }else if(type=="slow"){
        const QPolygonF crystal{{0,-34},{13,-19},{10,7},{-10,7},{-13,-19}};
        painter.setBrush(down(-34,7,QColor("#d0fbff"),QColor("#5bc7e3")));
        painter.setPen(QPen(QColor("#4399bc"),1.5));
        painter.drawPolygon(crystal);
        painter.setPen(QPen(QColor("#e9ffff"),2));
        painter.drawPolyline(QPolygonF{{0,-31},{-5,-18},{-3,3}});
    }else if(type=="arrow"){
        oval(painter,{-10,-16,20,27},down(-16,11,QColor("#bf8c54"),QColor("#875232")));
        painter.setPen(QPen(QColor("#81502f"),4,Qt::SolidLine,Qt::RoundCap));
        painter.drawArc(QRectF(-17,-28,34,31),20*16,140*16);
        painter.setPen(QPen(QColor("#ffe3a2"),1.6));
        painter.drawLine(QPointF(-15,-17),QPointF(15,-17));
        painter.setPen(QPen(QColor("#995f35"),2.6,Qt::SolidLine,Qt::RoundCap));
        painter.drawLine(QPointF(0,-8),QPointF(0,-30));
        painter.drawPolyline(QPolygonF{{-4,-25},{0,-32},{4,-25}});
    }
    Art::round(painter,{12,5,19,18},8,QColor("#775029"),QColor("#ffefb9"),1);
    Art::label(painter,{12,5,19,18},QString::number(level),12,QColor("#fff3c2"),700);
    painter.restore();
}
}
