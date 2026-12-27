#include "ui_contract.h"
#include "art.h"
#include "menu_controls.h"
#include <QApplication>
#include <QCheckBox>
#include <QDialog>
#include <QFontDatabase>
#include <QCloseEvent>
#include <QGraphicsView>
#include <QGraphicsSceneMouseEvent>
#include <QHBoxLayout>
#include <QImage>
#include <QInputDialog>
#include <QLineEdit>
#include <QMessageBox>
#include <QLabel>
#include <QPushButton>
#include <QShortcut>
#include <QShortcutEvent>
#include <QSlider>
#include <QStackedWidget>
#include <QTimer>
#include <QVariantAnimation>
#include <QVBoxLayout>
#include <QtMath>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFileInfo>
#include <QPainter>
#include <algorithm>
#include <cmath>
#include <optional>
#include <tuple>

#include "spring_art.h"
#include <QWindow>
#include <QSettings>
#include <QRandomGenerator>
#include <QDialogButtonBox>
using namespace UiData;
#include "arsenal.h"
#include "fieldbook.h"
#include "intermission.h"

static qreal cubeTowerRange(bool fan) {return fan?3.2:2.55;}

static const QPixmap& battlePix(const char* name) {
    static QHash<QByteArray,QPixmap> cache;
    const QByteArray key(name);
    auto it=cache.constFind(key);
    if(it==cache.cend()) it=cache.insert(key,QPixmap(QStringLiteral(":/battle/")+QString::fromLatin1(name)));
    return *it;
}
// 重甲精英「胖墩」：沿用胖乎乎的底图，压一层紫红色并放大，和普通小兵区分开
static const QPixmap& tankPix() {
    static const QPixmap pix=[]{
        QPixmap base=battlePix("enemy_grunt.png");
        if(base.isNull())return base;
        QPixmap tinted(base.size());tinted.fill(Qt::transparent);
        QPainter p(&tinted);
        p.drawPixmap(0,0,base);
        p.setCompositionMode(QPainter::CompositionMode_SourceAtop);
        p.fillRect(base.rect(),QColor(150,58,196,92));
        p.end();
        return tinted;
    }();
    return pix;
}
static void drawPix(QPainter& p,const QRectF& target,const QPixmap& pix) {
    if(!pix.isNull())p.drawPixmap(target,pix,QRectF(pix.rect()));
}
struct MirroredTile {
    QPixmap base, flipX, flipY, flipXY;
    explicit MirroredTile(const char* name)
        : base(battlePix(name)),
          flipX(base.transformed(QTransform().scale(-1,1))),
          flipY(base.transformed(QTransform().scale(1,-1))),
          flipXY(base.transformed(QTransform().scale(-1,-1))) {}
};
static const MirroredTile& grassTiles() {static const MirroredTile t("grass_tile.png");return t;}
static const MirroredTile& roadTiles() {static const MirroredTile t("stone_road.png");return t;}
static void drawMirroredTiled(QPainter& p,const QRectF& rect,const MirroredTile& tiles) {
    const qreal tw=tiles.base.width(), th=tiles.base.height();
    for(int iy=0;;++iy) {
        const qreal y=rect.top()+iy*th;
        if(y>=rect.bottom())break;
        for(int ix=0;;++ix) {
            const qreal x=rect.left()+ix*tw;
            if(x>=rect.right())break;
            const QPixmap& cell=(ix&1)?((iy&1)?tiles.flipXY:tiles.flipX)
                                      :((iy&1)?tiles.flipY:tiles.base);
            drawPix(p,QRectF(x,y,tw,th),cell);
        }
    }
}

static SpringArt::Terrain terrainFor(const Map& map) {
    if(map.cloud)return SpringArt::Terrain::Cloud;
    if(map.creekValley)return SpringArt::Terrain::Creek;
    return map.platforms?SpringArt::Terrain::Lake:SpringArt::Terrain::Meadow;
}

static bool usesGardenArt(const Map& map) {
    return map.springGarden || terrainFor(map)!=SpringArt::Terrain::Meadow;
}

// This transform is the only conversion between engine grid coordinates and pixels.
static QTransform gridTransform(const Map& map) {
    if(map.cloud)return QTransform(59,0,0,58,109,73);
    if(map.creekValley)return QTransform(54,0,0,55,160,52);
    if(usesGardenArt(map))return QTransform(61,0,0,61,110,56);
    return map.cube?QTransform(58,0,0,58,234,74):QTransform(58,0,0,58,118,158);
}

static QPainterPath roundedRoute(const QVector<QPointF>& points) {
    QPainterPath path;
    if(points.size()<2)return path;
    path.moveTo(points.first());
    for(int i=1;i+1<points.size();++i) {
        const auto corner=points[i];
        QLineF before(corner,points[i-1]);
        QLineF after(corner,points[i+1]);
        before.setLength(qMin(19./58,before.length()*.45));
        after.setLength(qMin(19./58,after.length()*.45));
        path.lineTo(before.p2());
        path.quadTo(corner,after.p2());
    }
    path.lineTo(points.last());
    return path;
}

class MapScene : public QGraphicsScene {
public:
    QHash<QString,EnemyType> enemyTypes;
    QHash<QString,QString> towerIcons;
    Map map;
    QPixmap gardenBoard;
    bool dismissOnOutside=false;
    Frame frame;
    std::optional<QPoint> selected;
    std::function<void(QPoint)> cellClicked;
    std::function<void(QString,int)> focusClicked;
    std::function<void()> cancelClicked;
    std::function<void()> pivotClicked;
    std::function<void()> rotationFinished;

    MapScene() {
        setSceneRect(0,0,1280,760);
        rotation.setDuration(420);
        rotation.setStartValue(0.);
        rotation.setEndValue(1.);
        rotation.setEasingCurve(QEasingCurve::InOutSine);
        connect(&rotation,&QVariantAnimation::valueChanged,this,[this]{update();});
        connect(&rotation,&QVariantAnimation::finished,this,[this]{
            if(rotationFinished)rotationFinished();
        });
    }
    QPointF firingCell(QPoint cell) const {
        if(!map.platforms || !rotating() || !map.platforms->contains(cell,frame.platformsFlipped))return cell;
        return gridTransform(map).inverted().map(platformPosition(cell));
    }
    bool rotating() const {return rotation.state()==QAbstractAnimation::Running;}
    QPointF screenPosition(QPointF cell) const {return gridTransform(map).map(cell);}
    QPointF entityPosition(QPointF pos) const {
        return screenPosition(frame.continuousCoordinates ? pos-QPointF(.5,.5) : pos);
    }
    void setMap(const Map& value) {
        rotation.stop();
        map=value;
        frame.platformsFlipped=false;
        frame.cubeStep=0;
        cubeDirection=0;
        rotation.setDuration(map.cube?680:420);
        if(map.cube) {
            for(int step=0;step<int(cubeRoads.size());++step) {
                QVector<QVector<QPointF>> paths;
                for(const auto& route:CubeLayout::network(step))paths.append(route);
                cubeRoads[step]=roadArea(paths,49);
            }
        }
        setSceneRect(0,0,1280,map.cube?960:usesGardenArt(map)?668:760);
        if(usesGardenArt(map))
            gardenBoard=SpringArt::board(sceneRect().size().toSize(),roadArea(map.paths,49),terrainFor(map));
        else gardenBoard={};
        update();
    }
    void setFrame(const Frame& value) {
        const bool changed=map.platforms && value.platformsFlipped!=frame.platformsFlipped;
        const bool cubeChanged=map.cube && value.cubeStep!=frame.cubeStep;
        if(changed && selected && map.platforms->contains(*selected,frame.platformsFlipped))
            selected.reset();
        if(cubeChanged) {
            const int delta=CubeLayout::wrap(value.cubeStep-frame.cubeStep);
            cubeDirection=delta==1?1:delta==7?-1:0;
            rotation.stop();
        }
        frame=value;
        if(changed || (cubeChanged && cubeDirection!=0))rotation.start();
        update();
    }
protected:
    void mousePressEvent(QGraphicsSceneMouseEvent* event) override {
        if(event->button()==Qt::RightButton) {
            if(cancelClicked)cancelClicked();
            event->accept();
            return;
        }
        if(event->button()!=Qt::LeftButton)return;
        if(rotating())return;
        if(dismissOnOutside && selected && cancelClicked){
            cancelClicked();event->accept();return;
        }
        if(map.platforms && QLineF(event->scenePos(),screenPosition(map.platforms->pivot)).length()<=30) {
            if(pivotClicked)pivotClicked();
            event->accept();
            return;
        }
        if(focusClicked && !frame.bosses.isEmpty()){
            for(const auto& e:frame.enemies)if(e.kind==MonsterKind::Boss &&
                QLineF(event->scenePos(),entityPosition(e.position)-QPointF(0,10)).length()<40){
                focusClicked("enemy",e.id.toInt());event->accept();return;
            }
        }
        if(focusClicked && !rotating()) {
            // Click priority: obstacle first (static), then nearest enemy within hit radius.
            const auto pos=event->scenePos();
            for(const auto& obstacle:frame.obstacles) {
                const auto bounds=obstacle.bounds();
                const auto center=screenPosition(QPointF(bounds.topLeft())+QPointF((bounds.width()-1)*.5,(bounds.height()-1)*.5));
                const qreal halfW=bounds.width()*58/2.-5,halfH=bounds.height()*58/2.-5;
                if(QRectF(center.x()-halfW,center.y()-halfH,halfW*2,halfH*2).contains(pos)) {
                    if(!obstacle.id.isEmpty()){focusClicked("obstacle",obstacle.id.toInt());event->accept();return;}
                }
            }
            int nearestId=0;double nearestDistance=28.;
            for(const auto& enemy:frame.enemies) {
                const double distance=QLineF(pos,entityPosition(enemy.position)).length();
                const int id=enemy.id.toInt();
                if(id>0 && distance<nearestDistance){nearestDistance=distance;nearestId=id;}
            }
            if(nearestId>0){focusClicked("enemy",nearestId);event->accept();return;}
        }
        const auto grid=gridTransform(map).inverted().map(event->scenePos());
        QPoint cell(qFloor(grid.x()+.5),qFloor(grid.y()+.5));
        if(cell.x()>=0 && cell.y()>=0 && cell.x()<map.columns && cell.y()<map.rows && cellClicked)
            {event->accept();cellClicked(cell);}
    }
    void drawBackground(QPainter* painter,const QRectF& visible) override {
        auto& p=*painter;
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        if(!gardenBoard.isNull())drawCampaign(p,visible);
        else {
        drawMirroredTiled(p,sceneRect(),grassTiles());
        if(map.cube)drawCube(p);
        else drawRoads(p,map.paths,49);
        if(map.platforms) {
            drawOuterBuildRows(p);
            drawPlatforms(p);
        }
        if(selected) {
            const auto center=screenPosition(*selected);
            if(map.cube && CubeLayout::canBuild(*selected) &&
               std::none_of(frame.obstacles.cbegin(),frame.obstacles.cend(),[&](const Obstacle& obstacle){
                   return obstacle.cell==*selected;
               })) {
                const auto tower=std::find_if(frame.towers.cbegin(),frame.towers.cend(),[&](const Tower& tower){
                    return tower.cell==*selected;
                });
                const qreal radius=cubeTowerRange(tower!=frame.towers.cend() && tower->type=="fan")*58;
                p.setPen(QPen(QColor("#2563a8"),2,Qt::DashLine));
                p.setBrush(Qt::NoBrush);
                p.drawEllipse(center,radius,radius);
            }
            p.setPen(QPen(QColor("#2563a8"),2,Qt::DashLine));
            p.setBrush(QColor(255,244,178,150));
            p.drawRoundedRect(QRectF(center.x()-26,center.y()-26,52,52),10,10);
        }
        for(const auto& o:frame.obstacles) {
            const auto span=o.bounds();
            const auto center=screenPosition(QPointF(span.topLeft())+QPointF((span.width()-1)*.5,(span.height()-1)*.5));
            const qreal halfW=span.width()*58/2.-5,halfH=span.height()*58/2.-5;
            const QRectF bounds(center.x()-halfW,center.y()-halfH,halfW*2,halfH*2);
            const char* sprite=nullptr;
            switch(o.kind) {
            case ObstacleKind::SmallRock:
            case ObstacleKind::LargeRock: sprite="obstacle_rock.png";break;
            case ObstacleKind::Tree: sprite="obstacle_tree.png";break;
            case ObstacleKind::Fence: sprite="obstacle_fence.png";break;
            case ObstacleKind::Well: sprite="obstacle_well.png";break;
            }
            p.save();
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(60,45,25,45));
            p.drawEllipse(QRectF(bounds.left()+8,bounds.bottom()-13,bounds.width()-16,13));
            if(sprite)drawPix(p,bounds.adjusted(-6,-12,6,4),battlePix(sprite));
            p.restore();
            // 可破坏障碍：掉血后显示血条，打掉给金币并腾出建塔格
            if(o.maxHealth>0 && o.health<o.maxHealth) {
                const qreal barW=qMin(bounds.width()+8,64.),barH=7.;
                const QRectF bar(center.x()-barW/2,bounds.top()-14,barW,barH);
                p.save();
                p.setPen(Qt::NoPen);
                p.setBrush(QColor(60,45,25,170));
                p.drawRoundedRect(bar,3.5,3.5);
                p.setBrush(QColor("#ffb638"));
                const qreal share=qBound(0.,double(o.health)/qMax(1.,double(o.maxHealth)),1.);
                p.drawRoundedRect(QRectF(bar.left(),bar.top(),bar.width()*share,barH),3.5,3.5);
                p.restore();
            }
        }
        for(const auto& t:frame.towers) {
            const bool moving=map.platforms && map.platforms->contains(t.cell,frame.platformsFlipped);
            const auto center=moving?platformPosition(t.cell):screenPosition(t.cell);
            const auto sceneTowerIcon=towerIcons.value(t.type);
            QString resource;
            if(t.type=="arrow"||sceneTowerIcon=="tower_arrow")resource=QStringLiteral(":/battle/tower_arrow.png");
            else if(t.type=="slow"||sceneTowerIcon=="tower_slow")resource=QStringLiteral(":/battle/tower_slow.png");
            else if(t.type=="bomb"||sceneTowerIcon=="tower_bomb")resource=QStringLiteral(":/battle/tower_bomb.png");
            else if(sceneTowerIcon.startsWith(":/"))resource=sceneTowerIcon;
            else resource=QStringLiteral(":/towers/%1-1.png").arg(t.type);
            QPixmap pix(resource);
            p.save();
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(60,45,25,55));
            p.drawEllipse(QRectF(center.x()-19,center.y()+14,38,10));
            if(!pix.isNull())drawPix(p,QRectF(center.x()-24,center.y()-27,48,48),pix);
            else {
                p.setPen(QPen(QColor("#2563a8"),2));
                p.setBrush(QColor("#d9e8f5"));
                p.drawEllipse(QRectF(center.x()-20,center.y()-20,40,40));
                p.drawText(QRectF(center.x()-20,center.y()-20,40,40),Qt::AlignCenter,QString::number(t.level));
            }
            p.setPen(QPen(QColor("#fff6da"),1.5));
            p.setBrush(QColor("#f09a3e"));
            p.drawEllipse(center+QPointF(16,16),9,9);
            p.setPen(Qt::white);
            QFont badge=p.font();badge.setPixelSize(11);badge.setBold(true);p.setFont(badge);
            p.drawText(QRectF(center+QPointF(7,7),QSizeF(18,18)),Qt::AlignCenter,QString::number(t.level));
            p.restore();
        }
        for(const auto& e:frame.enemies) {
            if(map.cube && rotating())continue;
            const auto center=entityPosition(e.position);
            const auto configured=enemyTypes.value(e.type);
            QString sprite;
            const bool tank=configured.icon=="enemy_tank" || e.type=="tank";
            if(e.type.isEmpty())sprite=e.kind==MonsterKind::Runner?QStringLiteral(":/battle/enemy_runner.png"):QStringLiteral(":/battle/enemy_grunt.png");
            else if(configured.icon=="enemy_runner")sprite=QStringLiteral(":/battle/enemy_runner.png");
            else if(configured.icon=="enemy_grunt"||tank)sprite=QStringLiteral(":/battle/enemy_grunt.png");
            p.save();
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(60,45,25,50));
            p.drawEllipse(QRectF(center.x()-14,center.y()+12,28,8));
            if(tank && !tankPix().isNull()) {
                p.setBrush(QColor(150,58,196,55));
                p.drawEllipse(center,30,30);
                drawPix(p,QRectF(center.x()-29,center.y()-33,58,58),tankPix());
            } else if(!sprite.isEmpty()) {
                drawPix(p,QRectF(center.x()-23,center.y()-26,46,46),QPixmap(sprite));
            } else {
                const QPolygonF triangle{center+QPointF(0,-10),center+QPointF(10,8),center+QPointF(-10,8)};
                p.setPen(QPen(QColor("#a23039"),2));
                p.setBrush(QColor("#aa657b"));
                if(e.kind==MonsterKind::Runner)p.drawPolygon(triangle);
                else p.drawEllipse(center,9,9);
            }
            if(!configured.name.isEmpty()) {
                p.setPen(QColor("#3d4b3a"));
                QFont label=p.font();label.setPixelSize(10);label.setBold(true);p.setFont(label);
                p.drawText(QRectF(center+QPointF(-45,14),QSizeF(90,16)),Qt::AlignCenter,configured.name);
            }
            const auto health=qBound(0.,double(e.health)/qMax(1.,e.maxHealth),1.);
            const qreal barHalf=tank?18:14,barY=center.y()-(tank?38:28);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor("#4a5a45"));
            p.drawRoundedRect(QRectF(center.x()-barHalf,barY,barHalf*2,5),2.5,2.5);
            p.setBrush(tank?QColor("#c86be0"):QColor("#7bd24a"));
            p.drawRoundedRect(QRectF(center.x()-barHalf,barY,barHalf*2*health,5),2.5,2.5);
            p.restore();
        }
        for(const auto& b:frame.bullets) {
            if(b.source) {
                if(rotating())continue;
                const auto source=screenPosition(*b.source);
                const auto target=entityPosition(b.position);
                const QLineF shot(source,target);
                p.setPen(QPen(QColor(255,214,110,140),2,Qt::DashLine));
                p.drawLine(shot.pointAt(.22),shot.pointAt(.87));
                p.setPen(QPen(QColor("#ffb638"),6,Qt::SolidLine,Qt::RoundCap));
                p.drawPoint(shot.pointAt(.70));
                continue;
            }
            p.setPen(QPen(QColor("#ffb638"),6,Qt::SolidLine,Qt::RoundCap));
            p.drawPoint(entityPosition(b.position));
        }
        const auto drawSpawn=[&](QPointF spawn) {
            const auto center=screenPosition(spawn);
            const QRectF bounds(center.x()-24,center.y()-26,48,48);
            drawPix(p,bounds,battlePix("portal_gate.png"));
        };
        const auto drawPortal=[&](const Portal& portal) {
            const auto center=screenPosition(portal.cell);
            p.save();
            p.setPen(QPen(portal.pair==0?QColor("#43c7c2"):QColor("#b58be8"),3));
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(center,24,24);
            drawPix(p,QRectF(center.x()-21,center.y()-23,42,42),battlePix("portal_gate.png"));
            p.restore();
        };
        if(map.cube) {
            const auto drawMarkers=[&](int step,qreal opacity) {
                p.save();
                p.setOpacity(opacity);
                p.setPen(QPen(QColor("#26384a"),2));
                const auto& network=CubeLayout::network(step);
                drawSpawn(network[0].first());
                drawSpawn(network[1].first());
                p.restore();
            };
            const qreal progress=cubeProgress();
            if(rotating())drawMarkers(previousCubeStep(),1-progress);
            drawMarkers(frame.cubeStep,progress);
        } else {
            for(const auto& spawn:map.spawns)drawSpawn(spawn);
            for(const auto& portal:map.portals)drawPortal(portal);
        }
        for(int i=0;i<map.barriers.size();++i) {
            const auto center=screenPosition(map.barriers[i]);
            const bool open=frame.gatesOpen.value(i,false);
            p.setPen(QPen(QColor(open?"#277050":"#a23039"),3));
            p.drawLine(center+QPointF(-21,-6),center+QPointF(-21,6));
            p.drawLine(center+QPointF(21,-6),center+QPointF(21,6));
            if(!open)
                p.drawLine(center+QPointF(-21,0),center+QPointF(21,0));
        }
        const auto goal=screenPosition(map.goal);
        p.save();
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(60,45,25,55));
        p.drawEllipse(QRectF(goal.x()-18,goal.y()+17,36,10));
        p.setPen(QPen(QColor("#ffd76f"),3));
        p.setBrush(QColor(255,244,190,110));
        p.drawEllipse(goal,29,29);
        drawPix(p,QRectF(goal.x()-27,goal.y()-30,54,54),battlePix("carrot_goal.png"));
        p.restore();
        if(map.platforms) {
            const auto pivot=screenPosition(map.platforms->pivot);
            p.setPen(QPen(QColor("#2563a8"),2,Qt::DashLine));
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(pivot,29,29);
        }
        }
        if(frame.focus && !gardenBoard.isNull()){
            const auto target=*frame.focus;
            auto mark=[&](QPointF c){
                p.save();
                c.ry()=qMax(10.,c.y());
                p.setPen(QPen(QColor("#fffbe5"),1.8));p.setBrush(QColor("#ef2127"));
                double r=6.5+.55*sin(frame.clock*6);
                p.drawEllipse(c,r,r);
                p.restore();
            };
            for(auto& e:frame.enemies)if(target.matches("enemy",e.id.toInt())){
                const auto* bs=e.kind==MonsterKind::Boss?frame.bossFor(e):nullptr;
                mark(entityPosition(e.position)-QPointF(bs && bs->cast>0?50:0,45*monsterSpec(e.kind).scale+11));
            }
            for(auto& o:frame.obstacles)if(target.matches("obstacle",o.id.toInt()))
                mark(screenPosition(o.cell+QPointF(.5,.5)*(o.size-1))-QPointF(0,40*o.size+10));
        }else if(frame.focus) {
            const auto& focus=*frame.focus;
            p.setPen(QPen(QColor("#d92d20"),3,Qt::DashLine));
            p.setBrush(Qt::NoBrush);
            if(focus.kind=="enemy") {
                for(const auto& enemy:frame.enemies)
                    if(enemy.id==QString::number(focus.id)) {
                        const auto center=entityPosition(enemy.position);
                        p.drawEllipse(center,20,20);
                        p.setPen(QColor("#d92d20"));
                        p.drawText(QRectF(center+QPointF(-30,-36),QSizeF(60,16)),Qt::AlignCenter,QStringLiteral("集火"));
                        break;
                    }
            } else if(focus.kind=="obstacle") {
                for(const auto& obstacle:frame.obstacles)
                    if(obstacle.id==QString::number(focus.id)) {
                        const auto span=obstacle.bounds();
                        const auto center=screenPosition(QPointF(span.topLeft())+QPointF((span.width()-1)*.5,(span.height()-1)*.5));
                        const qreal halfW=span.width()*58/2.-3,halfH=span.height()*58/2.-3;
                        p.drawRect(QRectF(center.x()-halfW,center.y()-halfH,halfW*2,halfH*2));
                        break;
                    }
            }
        }
    }
private:
    #include "battle_paint.inl"
    QVariantAnimation rotation;
    int cubeDirection=0;
    std::array<QPainterPath,8> cubeRoads;

    QPainterPath roadArea(const QVector<QVector<QPointF>>& paths,qreal width) const {
        QPainterPathStroker stroker;
        stroker.setWidth(width);stroker.setCapStyle(Qt::RoundCap);stroker.setJoinStyle(Qt::RoundJoin);
        QPainterPath roads;
        for(const auto& points:paths){
            const auto stroke=stroker.createStroke(gridTransform(map).map(roundedRoute(points)));
            // Keep shared sections of a route filled at each junction.
            if(terrainFor(map)!=SpringArt::Terrain::Meadow)roads.addPath(stroke);
            else roads=roads.united(stroke);
        }
        if(terrainFor(map)!=SpringArt::Terrain::Meadow){
            roads.setFillRule(Qt::WindingFill);
            return roads;
        }
        return roads.simplified();
    }
    void paintRoadArea(QPainter& p,const QPainterPath& area) const {
        p.save();
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(70,52,28,48));
        p.translate(0,5);
        p.drawPath(area);
        p.restore();
        p.save();
        p.setClipPath(area);
        drawMirroredTiled(p,sceneRect(),roadTiles());
        p.restore();
        p.setPen(QPen(QColor("#c9ab77"),3));
        p.setBrush(Qt::NoBrush);
        p.drawPath(area);
    }
    void drawRoads(QPainter& p,const QVector<QVector<QPointF>>& paths,qreal width) const {
        paintRoadArea(p,roadArea(paths,width));
    }
    qreal cubeProgress() const {return rotating()?rotation.currentValue().toReal():1.;}
    int previousCubeStep() const {return CubeLayout::wrap(frame.cubeStep-cubeDirection);}

    QTransform cubeMotion(int slot,qreal progress,qreal lift) const {
        if(!rotating() || slot<0 || slot==CubeLayout::core)return {};
        const auto end=screenPosition(CubeLayout::center(slot));
        const auto start=screenPosition(CubeLayout::center(CubeLayout::wrap(slot-cubeDirection)));
        const QPointF slide=end-start;
        QPointF outward(slide.y(),-slide.x());
        outward/=QLineF(start,end).length();
        const auto pivot=screenPosition(CubeLayout::center(CubeLayout::core));
        if(QPointF::dotProduct(outward,(start+end)/2-pivot)<0)outward=-outward;
        const auto position=QLineF(start,end).pointAt(progress)+outward*(23*lift);
        QTransform transform;
        transform.translate(position.x(),position.y());
        transform.rotate(-90*cubeDirection*(1-progress));
        transform.translate(-end.x(),-end.y());
        return transform;
    }
    void drawCubeConnections(QPainter& p,int step,qreal opacity) const {
        p.save();
        p.setOpacity(opacity);
        paintRoadArea(p,cubeRoads[step]);
        if(step<7) {
            const auto& next=CubeLayout::network(step+1);
            p.setPen(QPen(QColor("#653fa5"),2,Qt::DashLine));
            p.setBrush(Qt::NoBrush);
            for(int i=0;i<2;++i)
                p.drawEllipse(screenPosition(next[i].first()),12,12);
        }
        p.restore();
    }
    void drawCube(QPainter& p) const {
        constexpr qreal half=CubeLayout::side*58/2.;
        const qreal progress=cubeProgress();
        const qreal lift=rotating()?qSin(progress*3.141592653589793):0.;
        const auto pivot=screenPosition(CubeLayout::center(CubeLayout::core));
        const qreal boardHalf=half*3;
        const QRectF board(pivot-QPointF(boardHalf,boardHalf),QSizeF(boardHalf*2,boardHalf*2));
        p.fillRect(board,QColor("#e9eff5"));
        for(int slot=0;slot<=CubeLayout::core;++slot) {
            const int piece=slot==CubeLayout::core?slot:CubeLayout::pieceAt(slot,frame.cubeStep);
            const auto center=screenPosition(CubeLayout::center(slot));
            const auto motion=cubeMotion(slot,progress,lift);
            const auto movingCenter=motion.map(center);
            const qreal inset=slot==CubeLayout::core?0:45*lift;
            const qreal extent=half-inset;
            const QRectF bounds(movingCenter-QPointF(extent,extent),QSizeF(extent*2,extent*2));
            const QColor fill(slot==CubeLayout::core?"#e8eef5":piece%2==0?"#f8fafc":"#f0f4f8");
            p.setPen(QPen(QColor("#9aabb9"),slot==CubeLayout::core?2.4:1.25));
            p.setBrush(fill);
            p.drawRoundedRect(bounds,inset*.18,inset*.18);
            p.save();
            p.setClipRect(bounds);
            if(slot!=CubeLayout::core) {
                p.setWorldTransform(motion,true);
                const auto offset=QPointF(-half+12,-half+72)*(1-.58*lift);
                const auto corner=center+CubeLayout::quarterTurn(offset,frame.cubeStep);
                p.setOpacity(1-.45*lift);
                p.setPen(QPen(QColor("#889ba9"),1.6,Qt::SolidLine,Qt::RoundCap));
                p.drawLine(corner,corner+CubeLayout::quarterTurn({13,0},frame.cubeStep));
                p.drawLine(corner,corner+CubeLayout::quarterTurn({0,13},frame.cubeStep));
            }
            p.restore();
        }
        if(rotating())drawCubeConnections(p,previousCubeStep(),1-progress);
        drawCubeConnections(p,frame.cubeStep,progress);
        // These sockets are anchored to the board, even during a turn.
        p.setPen(QPen(QColor("#64758b"),1.5));
        p.setBrush(QColor("#f8fafc"));
        for(int slot=0;slot<CubeLayout::core;++slot) {
            for(int y:{-2,2})for(int x:{-2,2}) {
                const QPoint cell=CubeLayout::center(slot)+QPoint(x,y);
                const bool occupied=std::any_of(frame.obstacles.cbegin(),frame.obstacles.cend(),
                    [cell](const Obstacle& obstacle){return obstacle.cell==cell;})
                    || std::any_of(frame.towers.cbegin(),frame.towers.cend(),
                    [cell](const Tower& tower){return tower.cell==cell;});
                if(!occupied)p.drawEllipse(screenPosition(cell),5,5);
            }
        }
    }

    void drawOuterBuildRows(QPainter& p) const {
        p.setPen(QPen(QColor("#8193a6"),1.5,Qt::DashLine));
        p.setBrush(Qt::NoBrush);
        for(int row:{0,map.rows-1}) {
            const auto left=screenPosition({0,qreal(row)});
            const auto right=screenPosition({qreal(map.columns-1),qreal(row)});
            p.drawRect(QRectF(left-QPointF(26,26),right+QPointF(26,26)));
        }
    }
    QPointF platformPosition(QPoint finalCell) const {
        const auto end=screenPosition(finalCell);
        if(!rotating())return end;
        const auto start=screenPosition(map.platforms->opposite(finalCell));
        return QLineF(start,end).pointAt(rotation.currentValue().toReal());
    }

    void drawPlatforms(QPainter& p) const {
        const auto& platforms=*map.platforms;
        const auto pivot=screenPosition(platforms.pivot);
        for(const auto& strip:platforms.strips) {
            const auto left=platformPosition(frame.platformsFlipped?platforms.opposite(strip.topLeft()):strip.topLeft());
            const auto right=platformPosition(frame.platformsFlipped?platforms.opposite(strip.topRight()):strip.topRight());
            const QRectF deck(left-QPointF(29,27),right+QPointF(29,27));
            SpringArt::wing(p,deck,pivot);
        }
    }
};


class MapView : public QGraphicsView {
public:
    explicit MapView(QGraphicsScene* scene):QGraphicsView(scene) {
        setFrameShape(QFrame::NoFrame);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        connect(scene,&QGraphicsScene::sceneRectChanged,this,[this](const QRectF& bounds){
            fitInView(bounds,Qt::KeepAspectRatio);
        });
    }
    void resizeEvent(QResizeEvent* event) override {
        QGraphicsView::resizeEvent(event);
        fitInView(sceneRect(),Qt::KeepAspectRatio);
    }
};

static QString stageName(int level){
    if(level==1)return QStringLiteral("春芽秘径");
    return level==2?QStringLiteral("双翼回廊"):QStringLiteral("溪谷折径");
}

class ArtworkButton final : public QPushButton {
public:
    using QPushButton::QPushButton;
protected:
    void paintEvent(QPaintEvent*) override {
        if(!underMouse() && !hasFocus() && !isDown())return;
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(isDown()?QColor(120,65,0,28):QColor(255,255,255,16));
        painter.drawRoundedRect(rect(),height()/2.,height()/2.);
    }
};

class LevelCard final : public QPushButton {
public:
    LevelCard(int level, const QString& name, bool contract, QWidget* parent)
        : QPushButton(name,parent), level(level), contract(contract) {
        setAccessibleName(name);
        setCursor(Qt::PointingHandCursor);
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.scale(width()/330.,height()/290.);
        if(isDown())painter.translate(0,3);

        const QRectF card(6,4,318,270);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(51,59,23,110));
        painter.drawRoundedRect(card.translated(0,8),28,28);
        QLinearGradient cream(0,4,0,274);
        cream.setColorAt(0,underMouse()?QColor("#fffef4"):QColor("#fff6d6"));
        cream.setColorAt(1,QColor("#f3cb83"));
        painter.setPen(QPen(QColor("#d49544"),3));
        painter.setBrush(cream);
        painter.drawRoundedRect(card,28,28);

        const QRectF meadow(23,21,284,172);
        QLinearGradient grass(meadow.topLeft(),meadow.bottomRight());
        grass.setColorAt(0,level==2&&!contract?QColor("#acdcb1"):QColor("#c7e68b"));
        grass.setColorAt(1,level==3&&!contract?QColor("#78ce9c"):QColor("#98cd6e"));
        painter.setPen(QPen(QColor("#fcebc2"),2));
        painter.setBrush(grass);
        painter.drawRoundedRect(meadow,18,18);
        painter.save();
        painter.translate(meadow.topLeft()+QPointF(16,15));
        painter.scale(14.,15.);
        drawRoutePreview(painter);
        painter.restore();

        QFont font("Microsoft YaHei UI");
        font.setPixelSize(32);
        font.setWeight(QFont::Bold);
        painter.setFont(font);
        painter.setPen(QColor("#683c20"));
        painter.drawText(QRectF(14,201,302,61),Qt::AlignCenter,text());
        if(!isEnabled()){
            painter.setPen(Qt::NoPen);painter.setBrush(QColor(45,44,50,167));
            painter.drawRoundedRect(card,28,28);
            Art::label(painter,{15,94,300,65},QStringLiteral("通过上一关解锁"),26,QColor("#fff5cf"),800);
        }
        if(hasFocus()){
            painter.setBrush(Qt::NoBrush);
            painter.setPen(QPen(QColor("#75432a"),3));
            painter.drawRoundedRect(card.adjusted(5,5,-5,-5),24,24);
        }
    }

private:
    int level;
    bool contract;

    void drawRoutePreview(QPainter& painter) const {
        const auto road=[&painter](std::initializer_list<QPointF> points){
            QPolygonF path;
            for(const auto& point:points)path.append(point);
            painter.setPen(QPen(QColor("#b47f46"),1.05,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
            painter.drawPolyline(path);
            painter.setPen(QPen(QColor("#fae4ab"),.77,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
            painter.drawPolyline(path);
        };
        const auto portal=[&painter](QPointF point,const QColor& color){
            painter.setPen(QPen(color.darker(150),.13));
            painter.setBrush(color);
            painter.drawEllipse(point,.48,.48);
            painter.setBrush(QColor("#f7ffdf"));
            painter.drawEllipse(point,.20,.20);
        };
        QPointF goal;
        if(contract) {
            road({{0,4},{6,4},{6,8},{12,8},{12,2},{15,2}});
            goal={15,2};
        } else if(level==1) {
            road({{0,1},{9,1}});road({{4,1},{4,4},{9,4}});road({{3,8},{3,6},{9,6},{9,4}});
            road({{0,8},{8,8}});
            road({{11,8},{17,8},{17,4},{9,4}});
            road({{12,1},{17,1},{17,4}});
            portal({9,1},QColor("#36c7ba")); portal({11,8},QColor("#36c7ba"));
            portal({8,8},QColor("#b481ee")); portal({12,1},QColor("#b481ee"));
            goal={9,4};
        } else if(level==2) {
            road({{0,1},{7,1},{7,2.5},{9,2.5},{9,6.5},{11,6.5},{11,8},{18,8}});
            road({{18,1},{11,1},{11,2.5},{9,2.5}});
            road({{0,8},{7,8},{7,6.5},{9,6.5}});
            painter.setPen(QPen(QColor("#317eae"),.16));
            painter.setBrush(QColor("#75c9ee"));
            painter.drawRoundedRect(QRectF(0,5.5,6.1,.9),.26,.26);
            painter.drawRoundedRect(QRectF(12,2.5,6.1,.9),.26,.26);
            goal={9,4.5};
        } else {
            road({{4,2},{17,2}});
            road({{16,8},{10,8},{10,6},{2,6}});
            road({{1,4},{16,4},{16,6},{2,6}});
            portal({17,2},QColor("#ba87ee")); portal({16,8},QColor("#ba87ee"));
            goal={2,6};
        }
        Art::star(painter,goal,.73,QColor("#ffc852"));
    }
};

class GardenMenu : public QWidget {
    QPixmap cover;
    QString heading;
    QVector<QPair<QPushButton*,QRectF>> hotspots;
    QRectF artworkRect() const {
        QSizeF scaled=cover.size();
        scaled.scale(size(),Qt::KeepAspectRatio);
        return {(width()-scaled.width())/2,(height()-scaled.height())/2,scaled.width(),scaled.height()};
    }
    void positionButtons(){
        const auto r=artworkRect();
        for(const auto& [button,area]:hotspots)
            button->setGeometry(QRectF(r.x()+r.width()*area.x(),r.y()+r.height()*area.y(),
                                       r.width()*area.width(),r.height()*area.height()).toAlignedRect());
    }
public:
    explicit GardenMenu(const QString& resource,const QString& title={},
                        const QString& cornerBackground={})
        :cover(resource),heading(title){
        if(cover.isNull()||cornerBackground.isEmpty())return;
        const QPixmap background(cornerBackground);
        if(background.isNull())return;

        // The supplied cover has a white matte around its rounded corners.
        // Use the matching garden scene underneath the original artwork.
        QImage mask(cover.size(),QImage::Format_ARGB32_Premultiplied);
        mask.fill(Qt::white);
        const int radius=qRound(cover.width()*.030);
        const int feather=qMax(1,qRound(cover.width()*.008));
        const int extent=radius+feather;
        const auto smooth=[](qreal value){
            const auto t=qBound(0.,value,1.);
            return t*t*(3.-2.*t);
        };
        for(int y=0;y<extent;++y){
            for(int x=0;x<extent;++x){
                const auto distance=std::hypot(qMax(0,radius-x),qMax(0,radius-y));
                const auto outside=smooth((distance-radius+feather)/feather);
                const auto falloff=smooth(qreal(extent-qMax(x,y))/feather);
                const auto alpha=qRound(255*(1.-outside*falloff));
                const auto pixel=qRgba(alpha,alpha,alpha,alpha);
                mask.setPixel(x,y,pixel);
                mask.setPixel(mask.width()-1-x,y,pixel);
                mask.setPixel(x,mask.height()-1-y,pixel);
                mask.setPixel(mask.width()-1-x,mask.height()-1-y,pixel);
            }
        }
        QPixmap foreground(cover.size());
        foreground.fill(Qt::transparent);
        {
            QPainter painter(&foreground);
            painter.drawPixmap(0,0,cover);
            painter.setCompositionMode(QPainter::CompositionMode_DestinationIn);
            painter.drawImage(0,0,mask);
        }
        QPainter painter(&cover);
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        painter.drawPixmap(cover.rect(),background,background.rect());
        painter.drawPixmap(0,0,foreground);
    }
    void bind(QPushButton* button,QRectF area){hotspots.append({button,area});positionButtons();}
protected:
    void resizeEvent(QResizeEvent* e) override {QWidget::resizeEvent(e);positionButtons();}
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        if(!cover.isNull()){
            p.fillRect(rect(),QColor("#233b38"));
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            const auto artwork=artworkRect();
            p.drawPixmap(artwork,cover,cover.rect());
            if(!heading.isEmpty()){
                p.setRenderHint(QPainter::Antialiasing);
                p.translate(artwork.topLeft());
                p.scale(artwork.width()/1280.,artwork.height()/720.);
                const QRectF board(450,101,380,78);
                p.setPen(Qt::NoPen);
                p.setBrush(QColor(71,42,16,85));
                p.drawRoundedRect(board.translated(0,6),25,25);
                QLinearGradient wood(board.topLeft(),board.bottomLeft());
                wood.setColorAt(0,QColor("#f7b657"));
                wood.setColorAt(1,QColor("#ba6f35"));
                p.setPen(QPen(QColor("#8d4d2d"),3));
                p.setBrush(wood);
                p.drawRoundedRect(board,25,25);
                QFont title("Microsoft YaHei UI");
                title.setPixelSize(43);
                title.setWeight(QFont::Bold);
                p.setFont(title);
                p.setPen(QColor("#7e492b"));
                p.drawText(board.translated(0,2),Qt::AlignCenter,heading);
                p.setPen(QColor("#fff4be"));
                p.drawText(board,Qt::AlignCenter,heading);
            }
            return;
        }
        p.setRenderHint(QPainter::Antialiasing);
        p.scale(width()/1280.,height()/760.);
        Art::gardenSky(p);        Art::carrot(p,{200,510},1.15);
        Art::star(p,{360,230},13,QColor("#ffe789"));
        Art::star(p,{926,332},10,QColor("#fff4c4"));
    }
};
class BattleToolbar : public QWidget {
public:
    void setTerrain(SpringArt::Terrain value) {
        terrain=value;
        update();
    }
protected:
    void paintEvent(QPaintEvent* event) override {
        if(terrain==SpringArt::Terrain::Meadow){
            QWidget::paintEvent(event);
            return;
        }
        QPainter painter(this);
        SpringArt::battleBar(painter,rect(),terrain);
    }
private:
    SpringArt::Terrain terrain=SpringArt::Terrain::Meadow;
};

class BattleStats : public QLabel {
public:
    void present(const Frame& frame,bool useIcons) {
        lakeside=useIcons;
        gold=QString::number(frame.gold);
        health=QStringLiteral("%1 / %2").arg(frame.health).arg(frame.maxHealth);
        if(frame.shield>0)health+=QString("  盾%1").arg(frame.shield);
        wave=QStringLiteral("第 %1 / %2 波").arg(frame.wave).arg(frame.totalWaves);
        setText(QStringLiteral("金币 %1    生命 %2    %3").arg(gold,health,wave));
        update();
    }
protected:
    void paintEvent(QPaintEvent* event) override {
        if(!lakeside || text().isEmpty()){
            QLabel::paintEvent(event);
            return;
        }
        QPainter painter(this);
        SpringArt::battleStats(painter,rect(),gold,health,wave);
    }
private:
    bool lakeside=false;
    QString gold,health,wave;
};

class BattleTitle : public QLabel {
public:
    using QLabel::QLabel;

    void setDecorated(bool enabled) {
        decorated=enabled;
        update();
    }
protected:
    void paintEvent(QPaintEvent* event) override {
        if(!decorated){
            QLabel::paintEvent(event);
            return;
        }
        QPainter painter(this);
        SpringArt::battleTitle(painter,rect(),text());
    }
private:
    bool decorated=false;
};

class InterfaceWindow : public QWidget {
public:
    bool campaign=false;
    QPushButton *towerBook=nullptr,*monsterBook=nullptr;
    CampPage* bonusPage=nullptr;
    std::function<void(int)> onBonus;
    std::function<void(int)> onJump;
    std::function<void()> onRetry;
    void initAdventure(){
        campaign=true;kit={stock[0],stock[3],stock[4]};
        auto home=static_cast<GardenMenu*>(pages->widget(0));
        auto entry=[&](int i,QString title,auto action){
            auto button=new GardenAction(title,i,home);
            if(i<2)home->bind(button,{.193+.055*i,.043,.045,.080});
            else home->bind(button,{.405,.805,.19,.105});
            connect(button,&QPushButton::clicked,this,action);button->show();return button;
        };
        monsterBook=entry(0,"怪物图鉴",[this]{handbook(this,true);});
        towerBook=entry(1,"炮台图鉴",[this]{handbook(this,false);});
        entry(2,"出战配置",[this]{selectKit(this,"四关连闯",kit);});
        bonusPage=new CampPage;
        connect(bonusPage->depart,&QPushButton::clicked,this,[this]{
            if(onBonus && bonusPage->selection()>=0 && !bonusPage->loadout().isEmpty())onBonus(bonusPage->selection());
        });
        pages->addWidget(bonusPage);
    }
    QPushButton *advance;
    QVector<TowerType> kit;
    int unlocked=1;
    void unlock(int n){
        unlocked=qBound(1,qMax(unlocked,n),3);
        platformMapButton->setEnabled(unlocked>=2);
        cubeMapButton->setEnabled(unlocked>=3);
    }
    void prepare(int level){
        if(campaign && (level<1 || level>4))return;
        currentLevel=level;
        setWindowTitle(QStringLiteral("保卫萝卜 · ")+stageName(level));
        request(Action::Start);
    }
    CommandHandler onCommand;
    QStackedWidget* pages=new QStackedWidget;
    MapScene* scene=new MapScene;
    QPushButton *playButton,*startButton,*nextButton,*pauseButton,*speedButton,*upgradeButton,*sellButton,*focusCancelButton;
    QPushButton *platformMapButton,*cubeMapButton;
    QPushButton* portalLevelButton=nullptr;
    QPushButton *restartButton,*retryButton,*demoWinButton,*demoLoseButton,*demoExitButton;
    QVector<QPushButton*> towerButtons;
    BattleToolbar* toolbarFrame;
    BattleTitle* stageTitle;
    BattleStats* hud;
    QLabel *selection,*notice,*resultTitle,*resultSummary;

    bool contract=false; std::function<bool()> closePending;
    InterfaceWindow(bool useContract, bool usePreferences, bool hasPortalLevel=false)
        : contract(useContract), persistPreferences(usePreferences),
          preferences(usePreferences ? loadGamePreferences() : GamePreferences{}),
          audio(usePreferences) {
        scene->setParent(this);
        setWindowTitle(QStringLiteral("春芽秘径 · 界面组演示"));
        resize(1260,710);setMinimumSize(970,650);
        setStyleSheet(
            "QWidget{font:15px 'Microsoft YaHei UI';color:#244d43;background:#f7f1d8;}"
            "QPushButton{background:#ffdc8d;border:1px solid #d7ba7c;border-radius:12px;padding:10px;}"
            "QPushButton:hover{background:#ffedbc;}QPushButton:disabled{background:#d9dbd3;color:#85897e;border-color:#c2c7b9;}"
            "QLabel{background:transparent;}QLabel#title{font-size:46px;font-weight:800;}"
            "QGraphicsView{background:#f8fafc;border:1px solid #d7dee8;}");
        auto root=new QVBoxLayout(this);
        root->setContentsMargins(0,0,0,0);
        root->addWidget(pages);
        setWindowTitle("保卫萝卜");
        const QString gardenStyle =
            "QLabel{background:transparent;color:#315534;font:900 48px 'Microsoft YaHei UI';}"
            "QPushButton{background:#ffcf64;color:#593815;border:3px solid #925524;"
            "border-bottom:6px solid #925524;border-radius:24px;padding:10px 36px;font:bold 22px 'Microsoft YaHei UI';}"
            "QPushButton:hover{background:#ffe398;} QPushButton:pressed{background:#ffb643;}";
        auto menu=new GardenMenu(":/menu/cover.png",{},":/menu/levels.png");
        menu->setStyleSheet(gardenStyle);
        auto choose=new GardenMenu(":/menu/levels.png",QStringLiteral("选择关卡"));
        choose->setStyleSheet(gardenStyle);
        playButton=new ArtworkButton(menu);
        playButton->setAccessibleName("开始游戏");
        playButton->setCursor(Qt::PointingHandCursor);
        connect(playButton,&QPushButton::clicked,this,[this,choose]{
            audio.play(GameSound::Select);
            if(campaign){prepare(1);}else pages->setCurrentWidget(choose);
        });
        menu->bind(playButton,{.342,.597,.315,.171});
        const auto addMenuIcon = [this, menu](MenuIcon icon, const char* name, const QString& label,
                                              qreal x, auto action) {
            auto button = new MenuIconButton(icon, label, menu);
            button->setObjectName(name);
            menu->bind(button, {x, .043, .045, .080});
            connect(button, &QPushButton::clicked, this, [this, action] {
                audio.play(GameSound::Select);
                action();
            });
        };
        addMenuIcon(MenuIcon::Guide, "guideButton", QStringLiteral("玩法说明"), .028,
                    [this]{createGuideDialog(this)->open();});
        addMenuIcon(MenuIcon::Settings, "settingsButton", QStringLiteral("设置"), .083, [this]{
            createSettingsDialog(this, preferences,
                [this](GamePreferences updated){applyPreferences(updated);})->open();
        });
        addMenuIcon(MenuIcon::Exit, "exitButton", QStringLiteral("退出游戏"), .138, [this]{
            auto dialog = createExitDialog(this);
            connect(dialog, &QDialog::accepted, this, [this]{close();});
            dialog->open();
        });
        auto fullScreenShortcut = new QShortcut(QKeySequence(Qt::Key_F11), this);
        fullScreenShortcut->setAutoRepeat(false);
        connect(fullScreenShortcut, &QShortcut::activated, this, [this]{
            auto updated = preferences;
            updated.fullScreen = !isFullScreen();
            applyPreferences(updated);
        });
        auto jumpShortcut = new QShortcut(QKeySequence(Qt::Key_F9), this);
        jumpShortcut->setContext(Qt::ApplicationShortcut);
        jumpShortcut->setAutoRepeat(false);
        connect(jumpShortcut, &QShortcut::activated, this, [this]{
            if(!campaign) return;
            const bool pauseForInput = gameActive() && !latest.paused;
            if(pauseForInput) request(Action::Pause);
            bool ok=false;
            const QString code=QInputDialog::getText(this,QStringLiteral("跳关指令"),
                QStringLiteral("输入指令代码直接跳关：\nTD1 溪谷折径 · TD2 春芽秘径 · TD3 双翼回廊 · TD4 云顶折桥\n大小写不敏感，GO1 ~ GO4 同效；每关独立满血，已选增益全局保留"),
                QLineEdit::Normal,QString(),&ok).trimmed().toUpper();
            if(ok && !code.isEmpty()){
                int target=0;
                if(code=="TD1"||code=="GO1"||code=="LV1")target=1;
                else if(code=="TD2"||code=="GO2"||code=="LV2")target=2;
                else if(code=="TD3"||code=="GO3"||code=="LV3")target=3;
                else if(code=="TD4"||code=="GO4"||code=="LV4")target=4;
                if(target && onJump){unlock(4);onJump(target);}
                else QMessageBox::information(this,QStringLiteral("跳关指令"),
                    QStringLiteral("未识别的指令代码，请输入 TD1 ~ TD4（或 GO1 ~ GO4）。"));
            }
            if(pauseForInput && gameActive()) request(Action::Resume);
        });
        pages->addWidget(menu);
        const auto levelButton=[&](int level,qreal x){
            const auto name=contract&&level==1?QStringLiteral("林间小道"):stageName(level);
            auto button=new LevelCard(level,name,contract,choose);
            const qreal position=contract?(hasPortalLevel?.255:.385):x;
            choose->bind(button,{position,.345,.230,.413});
            if(contract&&level!=1)button->hide();
            connect(button,&QPushButton::clicked,this,[this,level]{prepare(level);});
            return button;
        };
        startButton=levelButton(1,.126);
        platformMapButton=levelButton(2,.385);
        cubeMapButton=levelButton(3,.644);
        if(contract&&hasPortalLevel){
            portalLevelButton=new LevelCard(1,stageName(1),false,choose);
            choose->bind(portalLevelButton,{.515,.345,.230,.413});
            connect(portalLevelButton,&QPushButton::clicked,this,[this]{
                currentLevel=2;
                setWindowTitle(QStringLiteral("保卫萝卜 · 春芽秘径"));
                request(Action::Start);
            });
        }
        auto back=new QPushButton(QStringLiteral("返回首页"),choose);
        back->setCursor(Qt::PointingHandCursor);
        choose->bind(back,{.045,.067,.106,.065});
        connect(back,&QPushButton::clicked,this,[this,menu]{pages->setCurrentWidget(menu);});
        back->setStyleSheet("QPushButton{background:#fff1cd;color:#754023;border:1px solid #cd934c;border-radius:14px;padding:5px 13px;}");
        auto game=new QWidget;
        auto gameLayout=new QVBoxLayout(game);
        toolbarFrame=new BattleToolbar;
        toolbarFrame->setObjectName("battleToolbar");
        auto toolbar=new QHBoxLayout(toolbarFrame);
        hud=new BattleStats;
        hud->setObjectName("battleStats");
        toolbar->addWidget(hud,1);
        stageTitle=new BattleTitle(QStringLiteral("春芽秘径"));
        stageTitle->setObjectName("springTitle");
        stageTitle->setAlignment(Qt::AlignCenter);
        stageTitle->hide();
        toolbar->addWidget(stageTitle);
        auto controlFrame=new QWidget;
        controlFrame->setObjectName("battleControls");
        auto controls=new QHBoxLayout(controlFrame);
        controls->setContentsMargins(0,0,0,0);
        controls->setSpacing(6);
        controls->addStretch();
        pauseButton=addButton(controls,QStringLiteral("暂停"),[this]{request(latest.paused?Action::Resume:Action::Pause);});
        speedButton=addButton(controls,QStringLiteral("×1"),[this]{request(Action::Speed);});
        nextButton=addButton(controls,QStringLiteral("开始下一波"),[this]{request(Action::NextWave);});
        addButton(controls,QStringLiteral("返回菜单"),[this]{request(Action::Quit);pages->setCurrentIndex(0);});
        toolbar->addWidget(controlFrame,1);
        gameLayout->addWidget(toolbarFrame);
        gameLayout->setContentsMargins(0,0,0,0);
        gameLayout->setSpacing(0);
        toolbar->setContentsMargins(10,4,10,4);
        mapView=new MapView(scene);
        gameLayout->addWidget(mapView,1);
        actionPanel=new QWidget(mapView->viewport());
        actionPanel->setObjectName("actionPanel");
        actionPanel->setStyleSheet("QWidget#actionPanel{background:#fff2ce;border:2px solid #bc924d;border-radius:12px;}");
        actionPanel->setFixedWidth(194);
        sidebar=new QVBoxLayout(actionPanel);        selection=new QLabel(QStringLiteral("点击地图上的空地或炮台"));
        selection->setWordWrap(true);sidebar->addWidget(selection);
        focusCancelButton=addButton(sidebar,QStringLiteral("取消集火"),[this]{
            if(latest.focus){Command c{Action::FocusFire};c.targetKind=latest.focus->kind;c.targetId=latest.focus->id;send(c);}
        });
        focusCancelButton->hide();
        towerList=new QVBoxLayout;sidebar->addLayout(towerList);
        upgradeButton=addButton(sidebar,QStringLiteral("升级"),[this]{request(Action::Upgrade);});
        sellButton=addButton(sidebar,QStringLiteral("铲除 / 出售"),[this]{request(Action::Sell);});
        dismissButton=addButton(sidebar,QStringLiteral("返回"),[this]{clearSelection();});
        cubeStatus=new QLabel;
        cubeStatus->setWordWrap(true);
        sidebar->addWidget(cubeStatus);
        cubeStatus->hide();
        sidebar->addStretch();

        demoWinButton=addButton(sidebar,QStringLiteral("预览通关结算"),[this]{receiveEvent({EventKind::Result,QStringLiteral("假数据通关演示"),true});});
        demoLoseButton=addButton(sidebar,QStringLiteral("预览失败结算"),[this]{receiveEvent({EventKind::Result,QStringLiteral("假数据失败演示"),false});});
        demoExitButton=addButton(sidebar,QStringLiteral("模拟引擎退出"),[this]{engineExited();});
        demoWinButton->hide();demoLoseButton->hide();demoExitButton->hide();
        notice=new QLabel(mapView->viewport());
        notice->setAttribute(Qt::WA_TransparentForMouseEvents);
        notice->setStyleSheet("background:rgba(255,249,224,205);padding:2px 8px;border-radius:6px;");
        notice->move(6,6);        pages->addWidget(game);

        auto result=new GardenMenu(":/menu/levels.png",{});auto resultLayout=new QVBoxLayout(result);
        resultLayout->setContentsMargins(250,180,250,60);resultLayout->addStretch();
        resultTitle=new QLabel;resultTitle->setObjectName("title");resultTitle->setAlignment(Qt::AlignCenter);
        resultLayout->addWidget(resultTitle);
        resultSummary=new QLabel;resultSummary->setWordWrap(true);resultSummary->setAlignment(Qt::AlignCenter);
        resultTitle->setStyleSheet("background:#fff4ca;color:#844315;border-radius:18px;padding:9px;");
        resultSummary->setStyleSheet("background:#fff7df;color:#714320;border-radius:12px;font:bold 19px 'Microsoft YaHei UI';padding:14px;");
        resultLayout->addWidget(resultSummary);
        advance=addButton(resultLayout,"下一关",[this]{prepare(currentLevel+1);});
        advance->hide();
        retryButton=addButton(resultLayout,QStringLiteral("从第 1 波重新开始"),[this]{if(onRetry)onRetry();});
        retryButton->hide();
        restartButton=addButton(resultLayout,QStringLiteral("再玩一次"),[this]{if(campaign)prepare(1);else request(Action::Start);});
        addButton(resultLayout,QStringLiteral("返回主菜单"),[this]{pages->setCurrentIndex(0);});
        result->setStyleSheet("QPushButton{background:#ffcf59;border:2px solid #d58a30;border-bottom:5px solid #ad692d;border-radius:16px;color:#673815;font:bold 18px 'Microsoft YaHei UI';padding:9px;}QPushButton:hover{background:#ffe088;}");
        resultLayout->addStretch();pages->addWidget(result);pages->addWidget(choose);

        auto pauseShortcut = new QShortcut(QKeySequence(Qt::Key_Space), game);
        pauseShortcut->setContext(Qt::WidgetWithChildrenShortcut);
        pauseShortcut->setAutoRepeat(false);
        connect(pauseShortcut, &QShortcut::activated, this, [this]{
            if(gameActive()) pauseButton->click();
        });
        for (int speed = 1; speed <= 3; ++speed) {
            auto shortcut = new QShortcut(QKeySequence(Qt::Key_0 + speed), game);
            shortcut->setContext(Qt::WidgetWithChildrenShortcut);
            shortcut->setAutoRepeat(false);
            connect(shortcut, &QShortcut::activated, this, [this, speed]{
                if(!gameActive() || latest.speed == speed) return;
                Command command{Action::Speed};
                command.speed = speed;
                send(command);
            });
        }
        scene->cellClicked=[this](QPoint cell){
            scene->selected=cell;
            if(campaign && !selectedTower() && !buildableSelection())scene->selected.reset();
            refreshSelection();scene->update();
        };
        scene->focusClicked=[this](const QString& kind,int id){
            if(campaign && latest.paused)return;scene->selected.reset();Command c{Action::FocusFire};c.targetKind=kind;c.targetId=id;
            const bool cancel=latest.focus && latest.focus->matches(kind,id);
            send(c);
            if(campaign){receiveEvent({EventKind::Notice,""});return;}
            receiveEvent({EventKind::Notice,cancel?QStringLiteral("已取消集火")
                :QStringLiteral("已集火 %1 #%2，再次点击可取消").arg(kind=="enemy"?QStringLiteral("怪物"):QStringLiteral("障碍")).arg(id)});
        };
        scene->cancelClicked=[this]{clearSelection();};
        scene->pivotClicked=[this]{
            if(canEdit() && scene->map.platforms
               && latest.platformsFlipped==scene->frame.platformsFlipped)
                request(Action::RotatePlatforms);
        };
        scene->rotationFinished=[this]{refreshSelection();};
        connect(&paintTimer,&QTimer::timeout,this,[this]{presentLatest();});
        paintTimer.start(16);
        refreshSelection();
        audio.setVolumes(preferences.music, preferences.effects);
        if(preferences.fullScreen) setWindowState(windowState() | Qt::WindowFullScreen);
    }
    bool eventFilter(QObject* obj,QEvent* event) override {
        if(campaign && scene->selected && event->type()==QEvent::MouseButtonPress){
            auto widget=qobject_cast<QWidget*>(obj);
            if(widget && widget->window()==this && widget!=actionPanel && !actionPanel->isAncestorOf(widget)
               && !mapView->isAncestorOf(widget) && widget!=mapView && !widget->isAncestorOf(mapView))clearSelection();
        }
        return QWidget::eventFilter(obj,event);
    }
    void stage(int n){
        currentLevel=n;
        setWindowTitle("保卫萝卜 · "+runName(n));
        clearSelection();
    }
    void resetContractGame(){
        available=false;dirty=false;latest=Frame{};
        scene->selected.reset();
        scene->setMap(Map{});scene->setFrame(latest);
        receiveConfig({});
        hud->clear();notice->clear();selection->clear();
        resultTitle->clear();resultSummary->clear();
    }
    void receiveMap(const Map& value) {
        scene->setMap(value);
        const auto terrain=terrainFor(value);
        const bool decorated=terrain!=SpringArt::Terrain::Meadow;
        stageTitle->setText(campaign?runName(currentLevel):stageName(value.creekValley?3:value.platforms?2:1));
        stageTitle->setVisible(usesGardenArt(value));
        stageTitle->setDecorated(decorated);
        toolbarFrame->setTerrain(terrain);
        mapView->setStyleSheet(decorated?QStringLiteral("QGraphicsView{border:0;}"):QString());
        toolbarFrame->layout()->setContentsMargins(decorated?28:10,decorated?11:4,
                                                    decorated?28:10,decorated?15:4);
        toolbarFrame->setStyleSheet(decorated?QStringLiteral(
            "QWidget#battleControls{background:transparent;border:0;}"
            "QLabel#battleStats{color:#713a18;font:bold 17px 'Microsoft YaHei UI';}"
            "QLabel#springTitle{font:bold 24px 'Microsoft YaHei UI';padding:5px 43px;}"
            "QPushButton{color:#6e370a;font:bold 15px 'Microsoft YaHei UI';"
            "background:qlineargradient(x1:0,y1:0,x2:0,y2:1,"
            "stop:0 #fff3b1,stop:.19 #ffdb68,stop:.51 #ffd853,stop:.57 #ffca2c,stop:1 #ffb628);"
            "border:1px solid #c68017;border-top-color:#fff6bc;border-bottom:3px solid #be7717;"
            "border-radius:13px;padding:7px 12px;}"
            "QPushButton:hover{background:#ffe47b;}"
            "QPushButton:focus{border-color:#874815;}"
            "QPushButton:pressed{background:#eeb03b;border-bottom:1px solid #9a5213;}"
            "QPushButton:disabled{color:#897768;background:#e7d8b4;border-color:#c9af86;}")
            :value.springGarden?QStringLiteral(
            "QWidget#battleToolbar{background:qlineargradient(x1:0,y1:0,x2:0,y2:1,"
            "stop:0 #fff3c5,stop:1 #f5d39b);border-bottom:4px solid #af733a;}"
            "QWidget#battleControls{background:transparent;border:0;}"
            "QLabel#battleStats{color:#623919;font:bold 16px 'Microsoft YaHei UI';padding-left:8px;}"
            "QLabel#springTitle{color:#fff1b9;font:bold 22px 'Microsoft YaHei UI';"
            "background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #e3a057,stop:1 #ad642d);"
            "border:2px solid #955126;border-radius:13px;padding:4px 19px;}"
            "QPushButton{color:#693914;font:bold 15px 'Microsoft YaHei UI';"
            "background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #ffef9c,stop:1 #ffbf4c);"
            "border:1px solid #cd8d33;border-bottom:3px solid #bd7629;border-radius:12px;padding:7px 12px;}"
            "QPushButton:hover{background:#ffe683;}"
            "QPushButton:focus{border-color:#875326;}"
            "QPushButton:pressed{background:#f8bd50;border-bottom:1px solid #bd7629;}"
            "QPushButton:disabled{color:#897768;background:#e7d8b4;border-color:#c9af86;}")
            :QString());
        cubeStatus->setVisible(value.cube);
    }
    void receiveConfig(const QVector<TowerType>& value,const QHash<QString,EnemyType>& enemies={}) {
        scene->enemyTypes=enemies;
        scene->towerIcons.clear();
        for(const auto& tower:value)scene->towerIcons.insert(tower.id,tower.icon);
        types=value;
        qDeleteAll(towerButtons);towerButtons.clear();
        for(const auto& type:types) {
            auto button=addButton(towerList,type.name+QStringLiteral(" · %1 金币").arg(type.buildCost),[this,id=type.id]{
                Command c{Action::Build};c.towerType=id;
                if(scene->selected)c.cell=*scene->selected;
                send(c);
            });
            towerButtons.append(button);
        }
        if(campaign)for(int i=0;i<types.size();i++){
            towerButtons[i]->setIcon(QIcon(towerImage(types[i])));
            towerButtons[i]->setIconSize({31,31});
        }
        refreshSelection();
    }
    // Bridge callbacks replace this value. Rendering happens on the 30 ms UI timer.
    void receiveFrame(const Frame& frame) {latest=frame;dirty=true;}
    void receiveEvent(const Event& event) {
        notice->setText(event.message);notice->adjustSize();notice->setVisible(!event.message.isEmpty());
        if(event.kind==EventKind::Result) {
            presentLatest();
            resultTitle->setText(event.won?QStringLiteral("守护成功"):QStringLiteral("守护失败"));
            resultSummary->setText(QStringLiteral("%1\n波次 %2 / %3    生命 %4    金币 %5")
                .arg(event.message).arg(latest.wave).arg(latest.totalWaves).arg(latest.health).arg(latest.gold));
            if(campaign){
                advance->hide();
                restartButton->setText("从第一关重新开始");
                if(currentLevel==4 && event.won)resultTitle->setText("四关全胜");
                if(!event.won){
                    retryButton->setText(QStringLiteral("从第 1 波重新开始 · 第 %1 关").arg(currentLevel));
                    retryButton->show();
                }else retryButton->hide();
            }else retryButton->hide();
            pages->setCurrentIndex(2);
        }
    }
    void engineExited() {
        available=false;
        notice->setText(QStringLiteral("引擎已退出。点击「重新开始」恢复演示。"));
        nextButton->setText(QStringLiteral("重新开始"));nextButton->setEnabled(true);
        pauseButton->setEnabled(false);speedButton->setEnabled(false);refreshSelection();
    }
    bool gameActive() const {return available && pages->currentIndex()==1;}
    void gameStarted() {
        available=true;scene->selected.reset();pages->setCurrentIndex(1);
        mapView->setFocus();
        if(campaign)notice->setText(scene->map.cloud?"奇数波开上桥，偶数波开下桥。红色裂地即将坍塌，请及时卖塔。":scene->map.platforms?"点击中央转轴切换翼台位置 · 上下沙岸和翼台可建塔":"点击空地建塔 · 点击怪物或障碍集火 · 再点一次取消");
        else if(scene->map.cube)
            notice->setText(QStringLiteral("怪物从两处入口分流，沿主路或外围支路进攻。"));
        else if(scene->map.platforms)
            notice->setText(QStringLiteral("最上行、最下行和蓝框内可建塔。点击星星外的转轴圆环，上下换位。"));
        else
            notice->setText(QStringLiteral("假数据已加载。点击空地选择炮台，使用「开始下一波」预览三波及结算。"));
        dirty=true;
    }
    void presentLatest() {
        if(!dirty)return;
        if(gameActive()) {
            if(latest.towers.size() > scene->frame.towers.size()) audio.play(GameSound::Build);
            if(latest.wave > scene->frame.wave) audio.play(GameSound::Wave);
        }
        dirty=false;scene->setFrame(latest);
        Frame display=latest;if(campaign && latest.wave==0)display.wave=1;
        hud->present(display,terrainFor(scene->map)!=SpringArt::Terrain::Meadow);
        pauseButton->setText(latest.paused?QStringLiteral("继续"):QStringLiteral("暂停"));
        pauseButton->setEnabled(available);speedButton->setEnabled(available);
        speedButton->setText(QStringLiteral("×%1").arg(latest.speed));
        nextButton->setText(!available?QStringLiteral("重新开始"):
            scene->map.cube?QStringLiteral("波次自动推进"):QStringLiteral("开始下一波"));
        if(campaign){
            nextButton->setText(latest.canNextWave?QString("%1 %2 秒").arg(latest.wave?"下波":"开战").arg(qCeil(latest.countdown)):"战斗中");
            nextButton->setAttribute(Qt::WA_TransparentForMouseEvents);
            nextButton->setFocusPolicy(Qt::NoFocus);
        }
        nextButton->setEnabled(!campaign && (!available || (latest.canNextWave && !latest.paused)));
        refreshSelection();
    }
private:
    Frame latest;
    QVector<TowerType> types;
    QVBoxLayout *sidebar,*towerList;
    MapView* mapView;
    QWidget* actionPanel;
    QPushButton* dismissButton;
    QLabel* cubeStatus;
    QTimer paintTimer;
    int currentLevel=1;
    bool available=true,dirty=false;
    bool persistPreferences;
    GamePreferences preferences;
    GameAudio audio;
    void applyPreferences(const GamePreferences& updated) {
        preferences = updated;
        audio.setVolumes(preferences.music, preferences.effects);
        if(preferences.fullScreen != isFullScreen()) {
            const auto state = preferences.fullScreen ? windowState() | Qt::WindowFullScreen
                                                      : windowState() & ~Qt::WindowFullScreen;
            setWindowState(state);
            show();
        }
        if(persistPreferences) saveGamePreferences(preferences);
    }
    void clearSelection() {
        scene->selected.reset();
        refreshSelection();
        scene->update();
    }
    template<class Layout,class Callback>
    QPushButton* addButton(Layout* layout,const QString& title,Callback callback) {
        auto button=new QPushButton(title);
        layout->addWidget(button);connect(button,&QPushButton::clicked,this,callback);return button;
    }
    const Tower* selectedTower() const {
        if(!scene->selected)return nullptr;
        for(const auto& tower:latest.towers)if(tower.cell==*scene->selected)return &tower;
        return nullptr;
    }
    bool buildableSelection() const {
        if(!scene->selected || latest.broken(*scene->selected) || !scene->map.canBuild(*scene->selected,latest.platformsFlipped)
           || selectedTower())return false;
        for(const auto& obstacle:latest.obstacles)
            if(obstacle.bounds().contains(*scene->selected))return false;
        return true;
    }
    bool canEdit() const {
        return gameActive() && (contract || !latest.paused) && !scene->rotating();
    }
    void refreshSelection() {
        const auto tower=selectedTower();
        const bool active=canEdit();
        for(int i=0;i<towerButtons.size();++i){
            auto button=towerButtons[i];
            bool full=false;
            if(campaign && types[i].id=="bomb"){
                int used=cannonCount(latest);
                full=used>=cannonLimit;
                auto slotsText=QString("%1/%2").arg(used).arg(cannonLimit);
                button->setText(full?"大炮已满 "+slotsText:QString("大炮 %1 · %2金").arg(slotsText).arg(types[i].buildCost));
            }
            button->setEnabled(active && !full && (contract?scene->selected.has_value():(buildableSelection() && latest.gold>=types[i].buildCost)));
        }
        upgradeButton->setEnabled(active && tower && (contract?true:(tower->upgradeCost>0 && latest.gold>=tower->upgradeCost)));
        sellButton->setEnabled(active && tower);
        if(scene->map.cube) {
            QString status=QStringLiteral("魔方布局 %1 / 8").arg(latest.cubeStep+1);
            if(!available)status+=QStringLiteral("\n自动旋转已停止");
            else if(latest.cubeSecondsLeft>=0) {
                auto countdown=latest.cubeStep==7?QStringLiteral("\n本轮剩余 %1 秒")
                                                  :QStringLiteral("\n下次旋转 %1 秒");
                if(latest.paused)countdown=QStringLiteral("\n已暂停 · 剩余 %1 秒");
                status+=countdown.arg(latest.cubeSecondsLeft);
            }
            if(latest.cubeStep<7)status+=QStringLiteral("\n紫色虚圈标出下轮入口");
            cubeStatus->setText(status);
        }
        upgradeButton->setText(tower?QStringLiteral("升级 · %1 金币").arg(tower->upgradeCost):QStringLiteral("升级"));
        sellButton->setText(tower?QStringLiteral("铲除 · 返 %1 金币").arg(tower->refund):QStringLiteral("铲除 / 出售"));
        if(tower && tower->level>=3)upgradeButton->setText("已满级"); if(tower)selection->setText(QStringLiteral("炮台 %1 · %2 级").arg(tower->id).arg(tower->level));
        else if(contract && scene->selected)selection->setText(QString("已选格子 (%1, %2)").arg(scene->selected->x()).arg(scene->selected->y()));
        else if(scene->selected)selection->setText(buildableSelection()?QStringLiteral("当前地块可建造"):QStringLiteral("当前地块不可建造"));
        else if(scene->map.cube)selection->setText(QStringLiteral("点击地图上的圆点建塔"));
        else selection->setText(scene->map.platforms
            ?QStringLiteral("点击蓝框或地图最上、最下行建塔。点击中央圆环旋转。")
            :QStringLiteral("点击地图上的空地或炮台"));
        notice->adjustSize();
        notice->setVisible(!notice->text().isEmpty() && latest.bosses.isEmpty());
        for(auto button:towerButtons)button->setVisible(!tower);
        upgradeButton->setVisible(tower!=nullptr);
        sellButton->setVisible(tower!=nullptr);
        focusCancelButton->setVisible(!campaign && latest.focus.has_value() && gameActive());
        focusCancelButton->setEnabled(active && latest.focus.has_value());
        if(latest.focus)focusCancelButton->setText(QStringLiteral("取消集火 · %1 #%2")
            .arg(latest.focus->kind=="enemy"?QStringLiteral("怪物"):QStringLiteral("障碍")).arg(latest.focus->id));
        dismissButton->setText(tower?"退出":"返回");
        dismissButton->setVisible(!campaign);
        if(!scene->selected || !gameActive()){
            if(latest.focus && gameActive() && !campaign) {
                for(auto button:towerButtons)button->hide();
                dismissButton->hide();
                actionPanel->adjustSize();
                actionPanel->move(12,12);actionPanel->show();actionPanel->raise();
            } else actionPanel->hide();
            return;
        }
        actionPanel->adjustSize();
        auto anchor=mapView->mapFromScene(scene->screenPosition(*scene->selected));
        auto viewport=mapView->viewport();
        int x=anchor.x()+24;
        if(x+actionPanel->width()>viewport->width())x=anchor.x()-24-actionPanel->width();
        actionPanel->move(qBound(0,x,qMax(0,viewport->width()-actionPanel->width())),
                          qBound(0,anchor.y()-actionPanel->height()/2,qMax(0,viewport->height()-actionPanel->height())));
        actionPanel->show();actionPanel->raise();    }
    void request(Action action) {
        if(!available && action==Action::NextWave)action=Action::Start;
        Command c{action};c.wave=latest.wave+1;c.speed=int(latest.speed)%3+1;
        if(scene->selected)c.cell=*scene->selected;
        if(const auto tower=selectedTower())c.towerId=tower->id;
        send(c);
    }
    void send(Command command) {
        command.level=currentLevel;
        if(onCommand)onCommand(command);
        else notice->setText(QStringLiteral("等待搭桥组连接"));
    }
    void closeEvent(QCloseEvent* event) override {
        bool pending=closePending && closePending();request(Action::Quit);if(pending)event->ignore();else event->accept();
    }
};

// Local UI fixture provider. The bridge team can replace this callback binding.
// The cube map also has a local playable mode for testing the layout.
class DemoData {
public:
    static constexpr int cubePeriodMs=8000;
    explicit DemoData(InterfaceWindow& window,int rotationPeriodMs=cubePeriodMs)
        :ui(window),rotationPeriodMs(rotationPeriodMs) {
        ui.onCommand=[this](const Command& command){handle(command);};
        cubeTimer.setInterval(50);
        cubeTimer.setTimerType(Qt::PreciseTimer);
        QObject::connect(&cubeTimer,&QTimer::timeout,&ui,[this]{tickCube();});
    }
    QVector<Command> commands;
private:
    InterfaceWindow& ui;
    Frame frame;
    Map map;
    int previewWave=1;
    int nextTowerId=1;
    const int rotationPeriodMs;
    QTimer cubeTimer;
    QElapsedTimer cubeClock;
    qint64 cubeRemainingMs=0;
    struct CubeRaider {
        Enemy enemy;
        int route;
        double entersAt;
        double travelTime;
        bool active=false;
    };
    struct CubeTravel {
        QPainterPath path;
        qreal length;
    };
    QVector<CubeRaider> cubeRaiders;
    std::array<CubeTravel,CubeLayout::routeCount> cubeRoutes;
    qint64 nextVolleyMs=0;

    void loadOriginalMap() {
        const Level original;
        map.paths={{{0,1},{9,1}},{{11,8},{17,8},{17,4},{9,4}},
                   {{0,8},{8,8}},{{12,1},{17,1},{17,4},{9,4}},
                   {{0,1},{4,1},{4,4},{9,4}},
                   {{0,8},{3,8},{3,6},{9,6},{9,4}},
                   {{14,4},{14,6},{9,6}}};
        map.spawns={original.gates[0],original.gates[1]};map.goal=original.goal;
        for(int i=0;i<2;++i) {
            map.portals.append({original.in[i],i,false});
            map.portals.append({original.out[i],i,true});
        }
        for(const auto& barrier:original.barriers)
            map.barriers.append(gridTransform(map).inverted().map(barrier.pos));
        frame.gatesOpen={true,false,true};
        for(int y=0;y<map.rows;++y)for(int x=0;x<map.columns;++x) {
            if(original.buildable({x,y}))map.buildable.append({x,y});
        }
        for(const auto& obstacle:original.obstacles)
            frame.obstacles.append({obstacle.cell,obstacle.kind,obstacle.size(),180,180});
        frame.enemies={{"e1",MonsterKind::Normal,{3,1},90,90},
                       {"e2",MonsterKind::Runner,{2,8},65,65}};
    }
    void loadPlatformMap() {
        map.goal={9,4.5};
        map.spawns={{0,1},{18,1},{0,8},{18,8}};
        map.portals={{{9,1},0,false},{{0,4.5},0,true},{{9,8},1,false},{{18,4.5},1,true}};
        for(int i=0;i<4;++i){
            const auto spawn=map.spawns[i];
            const auto entrance=map.portals[i<2?0:2].cell;
            const auto exit=map.portals[i<2?1:3].cell;
            const double x=i%2?11:7;
            const double y=i<2?2.5:6.5;
            addRoute({{spawn,entrance},{exit,map.goal}});
            addRoute({{spawn,{x,spawn.y()},{x,y},{9,y},map.goal}});
        }
        map.platforms=PlatformLayout{map.goal,{{0,3,7,1},{12,6,7,1}}};        for(int x=0;x<map.columns;++x) {
            map.buildable.append({x,0});
            map.buildable.append({x,map.rows-1});
        }
        const int bottom=map.rows-1;
        frame.obstacles={
            {{2,0},ObstacleKind::SmallRock,1,80,80},
            {{8,0},ObstacleKind::Fence,1,60,60},
            {{13,0},ObstacleKind::Well,1,100,100},
            {{17,0},ObstacleKind::SmallRock,1,80,80},
            {{1,bottom},ObstacleKind::Fence,1,60,60},
            {{6,bottom},ObstacleKind::Well,1,100,100},
            {{11,bottom},ObstacleKind::SmallRock,1,80,80},
            {{16,bottom},ObstacleKind::Fence,1,60,60},
            {{5,0},ObstacleKind::Tree,1,100,100},{{14,bottom},ObstacleKind::SmallRock,1,80,80}
        };
        populatePlatformWave();
    }
    void populatePlatformWave() {
        const int offset=previewWave-1;
        frame.enemies={{"upper-left",MonsterKind::Normal,{3.+offset,1},90,90},
                       {"upper-right",MonsterKind::Runner,{15.-offset,1},65,65},
                       {"lower-left",MonsterKind::Runner,{4.+offset,8},65,65},
                       {"lower-right",MonsterKind::Normal,{14.-offset,8},90,90}};
    }
    void loadCubeMap() {
        map.columns=map.rows=CubeLayout::size;
        map.goal=CubeLayout::center(CubeLayout::core);
        map.cube=true;
        frame.obstacles={
            {{4,0},ObstacleKind::SmallRock,1,80,80},
            {{10,4},ObstacleKind::Fence,1,60,60},
            {{10,14},ObstacleKind::Well,1,100,100},
            {{4,10},ObstacleKind::Fence,1,60,60},
            {{0,4},ObstacleKind::SmallRock,1,80,80},
            {{9,0},ObstacleKind::Fence,1,60,60},
            {{14,0},ObstacleKind::Well,1,100,100},
            {{0,14},ObstacleKind::SmallRock,1,80,80}
        };
        frame.health=frame.maxHealth=12;
        frame.canNextWave=false;
        startCubeRoute();
    }
    void startCubeRoute() {
        const auto& network=CubeLayout::network(frame.cubeStep);
        for(int i=0;i<int(network.size());++i) {
            const auto path=roundedRoute(network[i]);
            cubeRoutes[i]={path,path.length()};
        }
        cubeRemainingMs=rotationPeriodMs;
        nextVolleyMs=0;
        cubeRaiders.clear();
        frame.enemies.clear();
        frame.bullets.clear();
        frame.wave=frame.cubeStep<2?1:frame.cubeStep<5?2:3;
        const std::array<int,4> entryOrder{
            CubeLayout::firstDetour,CubeLayout::secondDetour,CubeLayout::linkRoute,frame.cubeStep%2
        };
        for(int i=0;i<int(entryOrder.size());++i) {
            const bool runner=i%2!=0;
            const int health=runner?32+8*frame.wave:44+10*frame.wave;
            const auto kind=runner?MonsterKind::Runner:MonsterKind::Normal;
            const QString id=QStringLiteral("cube-%1-%2").arg(frame.cubeStep).arg(i);
            const int route=entryOrder[i];
            const double entersAt=.18+i*.105;
            const double normalTravel=cubeRoutes[route].length/(runner?28.:20.4);
            // Even the longer routes must finish before the board turns again.
            const double travelTime=qMin(normalTravel,.98-entersAt);
            cubeRaiders.append({{id,kind,{},health,health},route,entersAt,travelTime});
        }
        updateCubeCountdown();
    }
    using Route=QVector<QVector<QPointF>>;
    QVector<Route> routes;
    void addRoute(Route route){
        routes.append(route);
        for(const auto& leg:route)map.paths.append(leg);
    }
    void loadReturnMap(){
        map.goal={2,6};map.spawns={{4,2},{1,4}};
        map.portals={{{17,2},0,false},{{16,8},0,true}};
        addRoute({{{4,2},{17,2}},{{16,8},{10,8},{10,6},map.goal}});
        addRoute({{{1,4},{16,4},{16,6},map.goal}});
        frame.obstacles={
            {{2,1},ObstacleKind::Tree,2,180,180},{{7,0},ObstacleKind::LargeRock,2,180,180},
            {{14,0},ObstacleKind::Tree,2,180,180},{{3,7},ObstacleKind::LargeRock,2,180,180},
            {{17,7},ObstacleKind::Tree,2,180,180},
            {{10,1},ObstacleKind::Fence,1,60,60},{{7,3},ObstacleKind::SmallRock,1,80,80},
            {{14,3},ObstacleKind::Well,1,100,100},{{4,5},ObstacleKind::Fence,1,60,60},
            {{8,7},ObstacleKind::SmallRock,1,80,80},{{17,6},ObstacleKind::SmallRock,1,80,80},
            {{0,6},ObstacleKind::Well,1,100,100},{{11,5},ObstacleKind::SmallRock,1,80,80},
            {{13,7},ObstacleKind::Fence,1,60,60},{{6,9},ObstacleKind::Fence,1,60,60},
            {{18,3},ObstacleKind::SmallRock,1,80,80}
        };        for(int y=0;y<map.rows;++y)for(int x=0;x<map.columns;++x){
            bool road=false;
            for(const auto& leg:map.paths)for(int i=1;i<leg.size();++i)
                road |= QRect(leg[i-1].toPoint(),leg[i].toPoint()).normalized().contains({x,y});
            if(!road)map.buildable.append({x,y});
        }
    }
    void showRoutePreview(){
        frame.bullets.clear();
        if(map.platforms){populatePlatformWave();return;}
        frame.enemies={{"upper",MonsterKind::Normal,{5.+previewWave,2},90,90},
                       {"middle",MonsterKind::Runner,{2.+previewWave,4},65,65}};
    }    void begin(int level) {
        routes.clear();
        cubeTimer.stop();
        frame=Frame{};
        map=Map{};
        previewWave=1;
        nextTowerId=1;
        if(level==3) {
            loadReturnMap();
        }
        else if(level==2)loadPlatformMap();
        else loadOriginalMap();
        if(!routes.isEmpty())showRoutePreview();
        ui.receiveMap(map);
        ui.receiveConfig({{"bottle",QStringLiteral("瓶子炮"),":/towers/bottle-1.png",100},
                          {"fan",QStringLiteral("风扇"),":/towers/fan-1.png",130}});
        ui.gameStarted();ui.receiveFrame(frame);
        if(map.cube)resumeCubeClock();
    }
    // One illustrative volley per action. The engine will supply live shots and health.
    void previewShots() {
        frame.bullets.clear();
        for(const auto& tower:frame.towers) {
            Enemy* closest=nullptr;
            qreal distance=0;
            for(auto& enemy:frame.enemies) {
                if(enemy.health<=0)continue;
                if(map.platforms) {
                    const auto pivotY=map.platforms->pivot.y();
                    if((enemy.position.y()<pivotY)!=(tower.cell.y()<pivotY))continue;
                }
                const auto candidate=QLineF(tower.cell,enemy.position).length();
                if(!closest || candidate<distance) {
                    closest=&enemy;
                    distance=candidate;
                }
            }
            if(closest) {
                frame.bullets.append({closest->position,QPointF(tower.cell)});
                closest->health=qMax(0.,closest->health-8);
            }
        }
        frame.enemies.removeIf([](const Enemy& enemy){return enemy.health==0;});
    }
    void rotatePlatforms() {
        if(!map.platforms || frame.paused)return;
        for(auto& tower:frame.towers)
            if(map.platforms->contains(tower.cell,frame.platformsFlipped))
                tower.cell=map.platforms->opposite(tower.cell);
        frame.platformsFlipped=!frame.platformsFlipped;
        previewShots();
        ui.receiveFrame(frame);
        ui.receiveEvent({EventKind::Notice,QStringLiteral("平台已上下换位。蓝色虚线表示示例炮台的射击方向。")});
    }
    void fireCubeTowers() {
        frame.bullets.clear();
        for(const auto& tower:frame.towers) {
            const bool fan=tower.type=="fan";
            const qreal range=cubeTowerRange(fan);
            const int damage=fan?12+4*tower.level:18+6*tower.level;
            CubeRaider* target=nullptr;
            for(auto& raider:cubeRaiders) {
                if(!raider.active || QLineF(tower.cell,raider.enemy.position).length()>range)continue;
                if(!target || raider.entersAt+raider.travelTime<target->entersAt+target->travelTime)
                    target=&raider;
            }
            if(!target)continue;
            frame.bullets.append({target->enemy.position,QPointF(tower.cell)});
            for(auto& raider:cubeRaiders) {
                if(!raider.active)continue;
                if(&raider!=target && (!fan || QLineF(target->enemy.position,raider.enemy.position).length()>1.2))
                    continue;
                raider.enemy.health=qMax(0.,raider.enemy.health-damage);
                if(raider.enemy.health==0) {
                    raider.active=false;
                    frame.gold+=24;
                }
            }
        }
    }
    void advanceCubeBattle() {
        const qint64 elapsed=rotationPeriodMs-cubeRemainingMs;
        const double fraction=double(elapsed)/rotationPeriodMs;
        for(auto& raider:cubeRaiders) {
            if(raider.enemy.health==0 || fraction<raider.entersAt)continue;
            const double progress=(fraction-raider.entersAt)/raider.travelTime;
            if(progress>=1) {
                frame.health=qMax(0,frame.health-1);
                raider.active=false;
                raider.enemy.health=0;
            } else {
                raider.active=true;
                const auto& route=cubeRoutes[raider.route];
                raider.enemy.position=route.path.pointAtPercent(route.path.percentAtLength(progress*route.length));
            }
        }
        if(elapsed>=nextVolleyMs) {
            fireCubeTowers();
            const qint64 interval=qRound64(rotationPeriodMs*.05);
            nextVolleyMs=qMax(nextVolleyMs+interval,elapsed+1);
        }
        frame.enemies.clear();
        for(const auto& raider:cubeRaiders)
            if(raider.active)frame.enemies.append(raider.enemy);
    }
    void resumeCubeClock() {
        cubeClock.start();
        cubeTimer.start();
    }
    void advanceCubeClock() {
        cubeRemainingMs=qMax<qint64>(0,cubeRemainingMs-qRound64(cubeClock.restart()*frame.speed));
    }
    void updateCubeCountdown() {
        frame.cubeSecondsLeft=int((cubeRemainingMs+999)/1000);
    }
    void tickCube() {
        if(!ui.gameActive()) {
            cubeTimer.stop();
            return;
        }
        advanceCubeClock();
        advanceCubeBattle();
        const bool routeDone=cubeRemainingMs==0;
        if(frame.health==0 || (routeDone && frame.cubeStep==7)) {
            cubeTimer.stop();
            ui.receiveFrame(frame);
            const bool won=frame.health>0;
            ui.receiveEvent({EventKind::Result,won?QStringLiteral("守住了全部路线"):QStringLiteral("怪物突破了防线"),won});
            return;
        }
        if(routeDone) {
            ++frame.cubeStep;
            frame.gold+=45;
            startCubeRoute();
            ui.receiveEvent({EventKind::Notice,frame.cubeStep==7
                ?QStringLiteral("最后一轮进攻开始，留意两处入口。")
                :QStringLiteral("道路已重新接通，留意新的岔口和汇合点。")});
        }
        updateCubeCountdown();
        ui.receiveFrame(frame);
    }
    void handle(const Command& c) {
        commands.append(c);
        switch(c.action) {
        case Action::Start:begin(c.level);break;
        case Action::Build: {
            const int price=c.towerType=="fan"?130:100;
            if(map.cube && (!CubeLayout::canBuild(c.cell) || frame.gold<price
                || std::any_of(frame.towers.begin(),frame.towers.end(),[&](const Tower& tower){return tower.cell==c.cell;})
                || std::any_of(frame.obstacles.begin(),frame.obstacles.end(),[&](const Obstacle& obstacle){return obstacle.cell==c.cell;})))
                break;
            frame.towers.append({QString("demo-tower-%1").arg(nextTowerId++),c.towerType,c.cell,1,140,price*3/5});
            frame.gold-=price;
            if(map.platforms)previewShots();
            ui.receiveFrame(frame);
            ui.receiveEvent({EventKind::Notice,map.cube?QStringLiteral("已建塔。蓝色圆圈标出炮台射程。")
                                                     :QStringLiteral("收到建塔操作，已返回示例炮台与金币状态")});
            break;
        }
        case Action::Upgrade:
            for(auto& tower:frame.towers)if(tower.id==c.towerId) {
                if(tower.upgradeCost<=0 || frame.gold<tower.upgradeCost)break;
                frame.gold-=tower.upgradeCost;
                tower.refund+=tower.upgradeCost*3/5;
                ++tower.level;
                tower.upgradeCost=tower.level<3?200:0;            }
            ui.receiveFrame(frame);break;
        case Action::Sell:
            for(int i=0;i<frame.towers.size();++i)if(frame.towers[i].id==c.towerId) {
                frame.gold+=frame.towers[i].refund;
                frame.towers.removeAt(i);break;
            }
            if(map.platforms)previewShots();

            ui.receiveFrame(frame);
            ui.receiveEvent({EventKind::Notice,map.cube?QStringLiteral("炮台已出售，可以在另一处底座重新布防。")
                                                     :QStringLiteral("收到出售操作，已返回示例空地与退款状态")});
            break;
        case Action::NextWave:
            if(map.cube)break;
            if(previewWave==3) {
                ui.receiveEvent({EventKind::Result,QStringLiteral("三波假数据演示完成"),true});
            } else {
                ++previewWave;
                frame.wave=previewWave;
                frame.gold=previewWave==2?640:820;
                frame.health=previewWave==2?18:16;
                if(!routes.isEmpty()) {
                    showRoutePreview();
                    if(map.platforms)previewShots();
                } else {
                    frame.enemies={{"e3",MonsterKind::Normal,{17,3},60,90},
                                   {"e4",MonsterKind::Runner,{17,5},40,65}};
                    frame.bullets={{{16.6,3}}};
                    frame.gatesOpen={previewWave==2,previewWave==3,previewWave==2};
                }
                ui.receiveFrame(frame);
                ui.receiveEvent({EventKind::Wave,QStringLiteral("第 %1 波假数据已显示").arg(previewWave)});
            }
            break;
        case Action::Pause:
            if(cubeTimer.isActive()) {
                advanceCubeClock();
                cubeTimer.stop();
                updateCubeCountdown();
            }
            frame.paused=true;
            ui.receiveFrame(frame);
            break;
        case Action::Resume:
            frame.paused=false;
            if(map.cube && ui.gameActive())resumeCubeClock();
            ui.receiveFrame(frame);
            break;
        case Action::Speed:
            if(cubeTimer.isActive())tickCube();
            frame.speed=c.speed;
            ui.receiveFrame(frame);
            break;
        case Action::Quit:cubeTimer.stop();break;
        case Action::RotatePlatforms:rotatePlatforms();break;
        }
    }
};

static void clickMap(MapScene* scene,QPointF cell,Qt::MouseButton button=Qt::LeftButton) {
    QGraphicsSceneMouseEvent event(QEvent::GraphicsSceneMousePress);
    event.setButton(button);
    event.setButtons(button);
    event.setScenePos(scene->screenPosition(cell));
    QApplication::sendEvent(scene,&event);
}

static void waitForEvents(int milliseconds) {
    QEventLoop loop;
    QTimer::singleShot(milliseconds,&loop,&QEventLoop::quit);
    loop.exec();
}

template<class Condition>
static bool waitFor(Condition condition,int timeoutMs) {
    QEventLoop loop;
    QTimer check;
    QObject::connect(&check,&QTimer::timeout,&loop,[&]{
        if(condition())loop.quit();
    });
    check.start(20);
    QTimer::singleShot(timeoutMs,&loop,&QEventLoop::quit);
    loop.exec();
    return condition();
}

static bool waitForCubeStep(const InterfaceWindow& ui,int step,int timeoutMs) {
    return waitFor([&]{return ui.scene->frame.cubeStep==step;},timeoutMs);
}

static bool verifyPlatformMap(InterfaceWindow& ui,DemoData& demo) {
    ui.platformMapButton->click();ui.presentLatest();
    if(demo.commands.last().level!=2 || !ui.scene->map.platforms || ui.scene->map.spawns.size()!=4)
        return false;
    for(const QPoint cell:{QPoint(4,0),QPoint(4,9),QPoint(4,6),QPoint(14,3)}) {
        clickMap(ui.scene,cell);
        if(!ui.towerButtons[0]->isEnabled())return false;
    }
    for(const QPoint cell:{QPoint(4,1),QPoint(4,3),QPoint(4,5),QPoint(14,6),QPoint(14,8)}) {
        clickMap(ui.scene,cell);
        if(ui.towerButtons[0]->isEnabled())return false;
    }
    for(const QPoint cell:{QPoint(2,0),QPoint(6,9)}) {
        clickMap(ui.scene,cell);
        if(ui.towerButtons[0]->isEnabled() || ui.towerButtons[1]->isEnabled())return false;
    }
    clickMap(ui.scene,{4,6});
    ui.towerButtons[0]->click();ui.presentLatest();
    const auto before=ui.scene->frame;
    if(before.towers.size()!=1 || before.bullets.size()!=1 || before.bullets.first().position.y()!=8)
        return false;
    clickMap(ui.scene,ui.scene->map.platforms->pivot);ui.presentLatest();
    const auto after=ui.scene->frame;
    if(demo.commands.last().action!=Action::RotatePlatforms || !after.platformsFlipped
       || !ui.scene->rotating() || after.towers.size()!=1 || after.bullets.size()!=1
       || after.towers.first().id!=before.towers.first().id || after.towers.first().cell!=QPoint(4,3)
       || after.bullets.first().position.y()!=1)
        return false;
    waitForEvents(500);
    clickMap(ui.scene,{4,6});
    if(ui.towerButtons[0]->isEnabled())return false;
    clickMap(ui.scene,{14,6});
    if(!ui.towerButtons[0]->isEnabled())return false;
    ui.pauseButton->click();ui.presentLatest();
    clickMap(ui.scene,ui.scene->map.platforms->pivot);
    if(demo.commands.last().action!=Action::Pause)return false;
    ui.pauseButton->click();ui.presentLatest();
    clickMap(ui.scene,ui.scene->map.platforms->pivot);ui.presentLatest();
    if(ui.scene->frame.platformsFlipped || ui.scene->frame.towers.first().cell!=QPoint(4,6)
       || ui.scene->frame.bullets.first().position.y()!=8)
        return false;
    ui.demoWinButton->click();
    ui.restartButton->click();ui.presentLatest();
    return demo.commands.last().level==2 && ui.pages->currentIndex()==1
        && !ui.scene->frame.platformsFlipped && ui.scene->frame.towers.isEmpty();
}

static bool verifyCubeMap(InterfaceWindow& ui,DemoData& demo,int periodMs) {
    ui.cubeMapButton->click();ui.presentLatest();
    const auto& map=ui.scene->map;
    if(demo.commands.last().level!=3 || !map.cube || ui.scene->frame.cubeStep!=0)
        return false;
    const auto goal=map.goal;
    const auto& firstRoute=CubeLayout::network(0).front();
    for(int step=0;step<8;++step) {
        const auto& network=CubeLayout::network(step);
        const auto firstEntrance=network[0].first();
        const auto secondEntrance=network[1].first();
        if(firstEntrance==secondEntrance)return false;
        for(const auto& path:network) {
            if(path.size()<2 || path.last()!=goal
                || (path.first()!=firstEntrance && path.first()!=secondEntrance))return false;
            for(int i=1;i<path.size();++i)
                if(path[i].x()!=path[i-1].x() && path[i].y()!=path[i-1].y())return false;
        }
        for(int lane=0;lane<2;++lane) {
            const auto& ground=network[CubeLayout::firstDetour+lane];
            if(ground.first()!=network[lane].first() || ground==network[lane])
                return false;
        }
        const auto& next=CubeLayout::network(step+1);
        for(int turn=0;turn<4;++turn) {
            const auto samePath=[&](const auto& from,const auto& to) {
                if(from.size()!=to.size())return false;
                for(int i=0;i<from.size();++i)
                    if(QLineF(goal+CubeLayout::quarterTurn(from[i]-goal,turn),to[i]).length()>.001)return false;
                return true;
            };
            const auto samePair=[&](int first,int second) {
                return samePath(network[0],next[first]) && samePath(network[1],next[second])
                    && samePath(network[CubeLayout::firstDetour],next[CubeLayout::firstDetour+first])
                    && samePath(network[CubeLayout::secondDetour],next[CubeLayout::firstDetour+second]);
            };
            if(samePath(network[CubeLayout::linkRoute],next[CubeLayout::linkRoute])
                && (samePair(0,1) || samePair(1,0)))
                return false;
        }
    }
    clickMap(ui.scene,goal);
    if(ui.towerButtons[0]->isEnabled())return false;
    clickMap(ui.scene,{4,0});
    if(ui.towerButtons[0]->isEnabled())return false;
    clickMap(ui.scene,{0,0});
    if(!ui.towerButtons[0]->isEnabled())return false;
    ui.towerButtons[0]->click();ui.presentLatest();
    if(ui.scene->frame.towers.size()!=1)return false;
    const auto towerId=ui.scene->frame.towers.first().id;
    ui.pauseButton->click();ui.presentLatest();
    const int pausedSeconds=ui.scene->frame.cubeSecondsLeft;
    waitForEvents(periodMs+100);
    if(ui.scene->frame.cubeStep!=0 || ui.scene->frame.cubeSecondsLeft!=pausedSeconds)return false;
    ui.pauseButton->click();ui.presentLatest();
    if(!waitFor([&]{return !ui.scene->frame.bullets.isEmpty();},periodMs))return false;
    bool sawLeftDetour=false,sawRightDetour=false;
    if(!waitFor([&]{
        for(const auto& enemy:ui.scene->frame.enemies) {
            if(enemy.id=="cube-0-0" && qAbs(enemy.position.x()-2)<.01 && enemy.position.y()>8)
                sawLeftDetour=true;
            if(enemy.id=="cube-0-1" && qAbs(enemy.position.x()-12)<.01 && enemy.position.y()<6)
                sawRightDetour=true;
        }
        return sawLeftDetour && sawRightDetour;
    },periodMs))return false;
    if(!waitFor([&]{
        return std::any_of(ui.scene->frame.enemies.cbegin(),ui.scene->frame.enemies.cend(),[](const Enemy& enemy){
            return enemy.id=="cube-0-2" && qAbs(enemy.position.y()-7)<.01
                && enemy.position.x()>3 && enemy.position.x()<7;
        });
    },periodMs))return false;
    if(!waitForCubeStep(ui,1,periodMs+1000))return false;
    const auto turned=ui.scene->frame;
    if(demo.commands.last().action!=Action::Resume || map.goal!=goal
       || CubeLayout::network(1).front()==firstRoute || !ui.scene->rotating()
       || turned.towers.first().cell!=QPoint(0,0) || turned.towers.first().id!=towerId
       || ui.scene->selected!=QPoint(0,0)
       || turned.obstacles.first().cell!=QPoint(4,0))
        return false;
    if(!waitFor([&]{return !ui.scene->rotating();},1500))return false;
    clickMap(ui.scene,{0,0});
    if(!ui.sellButton->isEnabled())return false;
    clickMap(ui.scene,{4,0});
    if(ui.towerButtons[0]->isEnabled())return false;
    if(!waitFor([&]{return !ui.scene->frame.enemies.isEmpty();},periodMs))return false;
    if(!ui.scene->frame.bullets.isEmpty())return false;
    if(!waitForCubeStep(ui,2,periodMs+1000))return false;
    ui.demoWinButton->click();
    ui.restartButton->click();ui.presentLatest();
    if(demo.commands.last().level!=3 || ui.pages->currentIndex()!=1
       || ui.scene->frame.cubeStep!=0 || !ui.scene->frame.towers.isEmpty())return false;
    // Pair towers at the current entrance and spread coverage to the other three sides.
    for(const QPoint cell:{QPoint(5,4),QPoint(9,4),QPoint(10,5),QPoint(9,10),QPoint(4,9)}) {
        clickMap(ui.scene,cell);
        ui.towerButtons[0]->click();ui.presentLatest();
    }
    if(ui.scene->frame.towers.size()!=5)return false;
    const std::array<QPoint,7> reinforcements{{{10,9},{5,10},{4,5},{5,0},{14,5},{9,14},{0,9}}};
    for(int step=1;step<=int(reinforcements.size());++step) {
        if(!waitForCubeStep(ui,step,periodMs+1000))return false;
        if(!waitFor([&]{return !ui.scene->rotating();},1500))return false;
        clickMap(ui.scene,reinforcements[step-1]);
        ui.towerButtons[0]->click();ui.presentLatest();
    }
    return waitFor([&]{return ui.pages->currentIndex()==2;},periodMs+1000)
        && ui.resultTitle->text()==QStringLiteral("守护成功") && ui.scene->frame.cubeStep==7;
}

static bool verifyMenuControls(InterfaceWindow& ui) {
    ui.findChild<QPushButton*>("guideButton")->click();
    auto guide = ui.findChild<QDialog*>("guideDialog");
    if(!guide || !guide->isVisible()) return false;
    guide->findChild<QPushButton*>("closeGuide")->click();
    QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);

    auto settingsButton = ui.findChild<QPushButton*>("settingsButton");
    settingsButton->click();
    auto settings = ui.findChild<QDialog*>("settingsDialog");
    if(!settings || !settings->isVisible()) return false;
    settings->findChild<QSlider*>("musicVolume")->setValue(30);
    settings->findChild<QSlider*>("effectsVolume")->setValue(0);
    settings->findChild<QCheckBox*>("fullScreen")->setChecked(true);
    settings->findChild<QPushButton*>("applySettings")->click();
    QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    if(!ui.isFullScreen()) return false;

    settingsButton->click();
    settings = ui.findChild<QDialog*>("settingsDialog");
    if(!settings || settings->findChild<QSlider*>("musicVolume")->value()!=30
       || settings->findChild<QSlider*>("effectsVolume")->value()!=0) return false;
    settings->findChild<QCheckBox*>("fullScreen")->setChecked(false);
    settings->findChild<QPushButton*>("applySettings")->click();
    QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    if(ui.isFullScreen()) return false;

    ui.findChild<QPushButton*>("exitButton")->click();
    auto exit = ui.findChild<QDialog*>("exitDialog");
    if(!exit || !exit->isVisible()) return false;
    exit->findChild<QPushButton*>("cancelExit")->click();
    QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    if(!ui.isVisible()) return false;

    ui.findChild<QPushButton*>("exitButton")->click();
    exit = ui.findChild<QDialog*>("exitDialog");
    if(!exit || !exit->isVisible()) return false;
    exit->findChild<QPushButton*>("dismissDialog")->click();
    QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    return ui.isVisible() && !ui.findChild<QDialog*>("exitDialog");
}

static bool verifyInterface(InterfaceWindow& ui,DemoData& demo,int periodMs) {
    ui.playButton->click();
    if(ui.pages->currentIndex()!=3)return false;
    ui.startButton->click();ui.presentLatest();
    if(ui.pages->currentIndex()!=1 || ui.towerButtons.size()!=2)return false;
    if(ui.scene->map.spawns.size()!=2 || ui.scene->map.portals.size()!=4 ||
       ui.scene->map.barriers.size()!=3 || !ui.scene->map.buildable.contains({7,7}))return false;
    const auto triggerShortcut = [&ui](Qt::Key key) {
        const QKeySequence sequence(key);
        for (auto shortcut : ui.pages->currentWidget()->findChildren<QShortcut*>()) {
            if(shortcut->key()!=sequence) continue;
            QShortcutEvent event(sequence, shortcut);
            QApplication::sendEvent(shortcut, &event);
            ui.presentLatest();
            return;
        }
    };
    triggerShortcut(Qt::Key_3);
    if(ui.scene->frame.speed!=3) return false;
    triggerShortcut(Qt::Key_1);
    if(ui.scene->frame.speed!=1) return false;
    triggerShortcut(Qt::Key_Space);
    if(!ui.scene->frame.paused) return false;
    triggerShortcut(Qt::Key_Space);
    if(ui.scene->frame.paused) return false;
    ui.scene->cellClicked({7,7});
    clickMap(ui.scene,{7,7},Qt::RightButton);
    if(ui.scene->selected) return false;
    ui.scene->cellClicked({7,7});
    if(!ui.towerButtons[0]->isEnabled())return false;
    ui.towerButtons[1]->click();ui.presentLatest();
    if(demo.commands.last().action!=Action::Build || demo.commands.last().cell!=QPoint(7,7) ||
       demo.commands.last().towerType!="fan" || ui.scene->frame.towers.size()!=1)return false;
    auto savedFrame=ui.scene->frame;
    auto poorFrame=savedFrame;poorFrame.gold=0;ui.receiveFrame(poorFrame);ui.presentLatest();
    if(ui.upgradeButton->isEnabled())return false;
    const auto count=demo.commands.size();ui.upgradeButton->click();
    if(demo.commands.size()!=count)return false;
    auto state=ui.scene->frame;state.gold=300;ui.receiveFrame(state);ui.presentLatest();
    ui.upgradeButton->click();ui.presentLatest();
    if(demo.commands.last().towerId.isEmpty() || ui.scene->frame.towers.first().level!=2)return false;
    ui.sellButton->click();ui.presentLatest();
    if(!ui.scene->frame.towers.isEmpty())return false;
    ui.pauseButton->click();ui.presentLatest();
    if(!ui.scene->frame.paused || ui.nextButton->isEnabled())return false;
    ui.pauseButton->click();ui.presentLatest();
    ui.speedButton->click();ui.presentLatest();
    if(ui.scene->frame.speed!=2)return false;
    for(int i=0;i<3;++i) {ui.nextButton->click();ui.presentLatest();}
    if(ui.pages->currentIndex()!=2)return false;
    ui.restartButton->click();ui.presentLatest();ui.demoLoseButton->click();
    if(ui.resultTitle->text()!=QStringLiteral("守护失败"))return false;
    ui.restartButton->click();ui.presentLatest();ui.demoExitButton->click();
    if(ui.pauseButton->isEnabled() || !ui.notice->text().contains(QStringLiteral("引擎已退出")))return false;
    ui.nextButton->click();ui.presentLatest();
    if(!ui.pauseButton->isEnabled() || ui.pages->currentIndex()!=1)return false;
    ui.scene->cellClicked({2,3});
    if(ui.towerButtons[0]->isEnabled())return false;
    ui.platformMapButton->click();ui.presentLatest();
    if(ui.scene->map.portals.size()!=4 || !ui.scene->map.platforms)return false;
    clickMap(ui.scene,{4,3});ui.towerButtons[0]->click();ui.presentLatest();
    clickMap(ui.scene,ui.scene->map.platforms->pivot);ui.presentLatest();
    if(ui.scene->frame.towers.isEmpty() || ui.scene->frame.towers.first().cell!=QPoint(4,6))return false;
    ui.cubeMapButton->click();ui.presentLatest();
    return ui.scene->map.portals.size()==2 && ui.scene->map.spawns.size()==2 && ui.scene->map.goal==QPointF(2,6) && !ui.scene->frame.obstacles.isEmpty();
}

#include "campaign.h"
#include "contract_session.h"
int main(int argc,char** argv) {
    QApplication app(argc,argv);
#ifdef Q_OS_WIN
    const auto fonts=QDir(qEnvironmentVariable("WINDIR")).filePath("Fonts/");
    QFontDatabase::addApplicationFont(fonts+"msyh.ttc");
    QFontDatabase::addApplicationFont(fonts+"msyhbd.ttc");
#endif
    const bool portalSmoke=app.arguments().contains("--portal-smoke");
    const bool forceMock=app.arguments().contains("--contract-smoke");
    const bool localSmoke=app.arguments().contains("--smoke");
    QString engineRoot=qEnvironmentVariable("CARROTTD_ENGINE_ROOT");
    bool autoContract=false;
    if(engineRoot.isEmpty() && !forceMock && !localSmoke){
        // 桌面分发包：exe 同目录（或其上级）带 source/ 时自动进入真实引擎联调模式
        const QDir exeDir(QCoreApplication::applicationDirPath());
        for(const QString& rel:{QStringLiteral("source"),QStringLiteral("."),QStringLiteral("../source")}){
            const QDir candidate(exeDir.filePath(rel));
            if(QFileInfo::exists(candidate.filePath("engine/main.py"))){
                engineRoot=candidate.absolutePath();
                qputenv("CARROTTD_ENGINE_ROOT",engineRoot.toUtf8());
                autoContract=true;
                break;
            }
        }
    }
    const bool contract = autoContract || portalSmoke || app.arguments().contains("--contract")
        || forceMock || app.arguments().contains("--focus-smoke");
    const bool portalAvailable=contract && !engineRoot.isEmpty()
        && QFileInfo(QDir(engineRoot).filePath("engine/core/portal_path.py")).isFile();
    const bool usePreferences = !app.arguments().contains("--smoke")
        && !portalSmoke && !app.arguments().contains("--contract-smoke")
        && !app.arguments().contains("--focus-smoke")
        && !app.arguments().contains("--snapshots");
    if(!portalSmoke && !forceMock && !localSmoke && !app.arguments().contains("--focus-smoke")
       && !app.arguments().contains("--contract") && !app.arguments().contains("--snapshots")){
        bool test=app.arguments().contains("--campaign-test");
        InterfaceWindow game(false,!test);
        Campaign story(game,test);
        game.show();
        if(test)return story.test();
        return app.exec();
    }
    InterfaceWindow ui(contract,usePreferences,portalAvailable);
    if(contract){ContractSession session(ui,engineRoot);ui.show();
        if(portalSmoke){
            if(!ui.portalLevelButton)return 30;
            ui.playButton->click();
            if(!ui.portalLevelButton->isVisible())return 31;
            ui.portalLevelButton->click();
            if(!waitFor([&]{return ui.gameActive()&&ui.scene->map.portals.size()==4;},6000))return 32;
            const auto& map=ui.scene->map;
            if(map.columns!=19 || map.spawns.size()!=2 || map.paths.size()!=4
               || map.buildable.contains(QPoint(9,1)) || !map.buildable.contains(QPoint(10,5)))return 33;
            clickMap(ui.scene,{9,1});
            ui.towerButtons.first()->click();
            if(!waitFor([&]{return ui.notice->text().contains("blocked");},5000))return 34;
            ui.nextButton->click();  // 跳过首波准备时间，直接测传送阵穿越
            for(int speed:{2,3}){
                ui.speedButton->click();
                if(!waitFor([&]{return ui.scene->frame.speed==speed;},5000))return 35;
            }
            const auto bothPortalsCrossed=[&]{
                bool upper=false,lower=false;
                for(const auto& enemy:ui.scene->frame.enemies){
                    const auto pos=enemy.position;
                    upper|=qAbs(pos.y()-8.5)<.01 && pos.x()>=11.5;
                    lower|=qAbs(pos.y()-1.5)<.01 && pos.x()>=12.5;
                }
                return upper&&lower;
            };
            if(!waitFor(bothPortalsCrossed,9000))return 36;
            ui.close();
            return waitFor([&]{return !ui.isVisible();},5000)?0:37;
        }
        if(app.arguments().contains("--focus-smoke")){
            if(engineRoot.isEmpty() || !QFileInfo(QDir(engineRoot).filePath("engine/core/focus_fire.py")).isFile())return 40;
            ui.playButton->click();ui.startButton->click();
            auto awaitFrame=[&](auto predicate,int timeoutMs){
                QElapsedTimer elapsed;elapsed.start();
                while(!predicate() && elapsed.elapsed()<timeoutMs)waitForEvents(20);
                return predicate();
            };
            if(!awaitFrame([&]{return ui.gameActive() && ui.scene->frame.gold==200;},6000))return 41;
            if(!awaitFrame([&]{return !ui.scene->frame.enemies.isEmpty()
                && ui.scene->frame.enemies.first().id.toInt()>0;},12000))return 42;
            const int enemyId=ui.scene->frame.enemies.first().id.toInt();
            const auto clickFirstEnemy=[&]{
                QGraphicsSceneMouseEvent event(QEvent::GraphicsSceneMousePress);
                event.setButton(Qt::LeftButton);event.setButtons(Qt::LeftButton);
                event.setScenePos(ui.scene->entityPosition(ui.scene->frame.enemies.first().position));
                QApplication::sendEvent(ui.scene,&event);
            };
            clickFirstEnemy();
            if(!awaitFrame([&]{return ui.scene->frame.focus
                && ui.scene->frame.focus->matches("enemy",enemyId);},5000))return 43;
            if(ui.focusCancelButton->isHidden())return 44;
            ui.focusCancelButton->click();
            if(!awaitFrame([&]{return !ui.scene->frame.focus.has_value();},5000))return 45;
            Command c{Action::FocusFire};c.targetKind="enemy";c.targetId=enemyId;ui.onCommand(c);
            if(!awaitFrame([&]{return ui.scene->frame.focus
                && ui.scene->frame.focus->matches("enemy",enemyId);},5000))return 46;
            ui.close();
            return awaitFrame([&]{return !ui.isVisible();},5000)?0:47;
        }
        if(app.arguments().contains("--contract-smoke")){
            ui.playButton->click();ui.startButton->click();
            auto wait=[&](auto predicate){QElapsedTimer elapsed;elapsed.start();while(!predicate() && elapsed.elapsed()<6000)waitForEvents(15);return predicate();};
            if(!wait([&]{return ui.gameActive() && ui.scene->frame.gold==200;}))return 11;
            if(ui.scene->map.columns!=16 || ui.towerButtons.size()!=3)return 12;
            ui.scene->cellClicked({3,3});ui.towerButtons.first()->click();
            if(!wait([&]{return ui.scene->frame.gold==140;}))return 13;
            if(!ui.towerButtons.first()->isHidden() || ui.upgradeButton->isHidden())return 18;
            Command duplicate{Action::Build};duplicate.cell={3,3};duplicate.towerType="arrow";ui.onCommand(duplicate);
            if(!wait([&]{return ui.notice->text().contains("occupied");}))return 16;
            if(ui.scene->enemyTypes.value("runner").icon!="enemy_runner")return 17;
            ui.speedButton->click();
            if(!wait([&]{return ui.scene->frame.speed==2;}))return 14;
            ui.nextButton->click();
            QElapsedTimer battle;battle.start();
            while(ui.pages->currentIndex()!=2 && battle.elapsed()<240000)waitForEvents(30);
            if(ui.pages->currentIndex()!=2)return 19;
            ui.restartButton->click();
            if(ui.scene->selected || !ui.scene->frame.towers.isEmpty() || !ui.hud->text().isEmpty())return 20;
            if(!wait([&]{return ui.gameActive() && ui.scene->frame.gold==200 && ui.scene->frame.wave==0;}))return 21;
            ui.close();
            return wait([&]{return !ui.isVisible();})?0:15;
        }
        return app.exec();}
    if(app.arguments().contains("--smoke")) {
        constexpr int testPeriodMs=1500;
        DemoData demo(ui,testPeriodMs);
        ui.show();
        QApplication::processEvents();
        if(!verifyMenuControls(ui)) return 2;
        if(!verifyInterface(ui,demo,testPeriodMs)) return 1;
        ui.pages->setCurrentIndex(0);
        ui.findChild<QPushButton*>("exitButton")->click();
        ui.findChild<QDialog*>("exitDialog")->findChild<QPushButton*>("confirmExit")->click();
        return ui.isVisible() ? 3 : 0;
    }
    DemoData demo(ui);
    ui.show();
    const int index=app.arguments().indexOf("--snapshots");
    if(index>=0 && index+1<app.arguments().size()) {
        const QString folder=app.arguments()[index+1];
        QDir().mkpath(folder);app.processEvents();
        bool ok=ui.grab().save(folder+"/ui-menu.png");
        for (const auto& [button, dialog, file] : {
            std::tuple{"settingsButton", "settingsDialog", "/ui-settings.png"},
            std::tuple{"guideButton", "guideDialog", "/ui-guide.png"},
            std::tuple{"exitButton", "exitDialog", "/ui-exit.png"}
        }) {
            ui.findChild<QPushButton*>(button)->click();
            auto popup = ui.findChild<QDialog*>(dialog);
            app.processEvents();
            ok = popup->grab().save(folder + file) && ok;
            popup->reject();
        }
        ui.playButton->click();app.processEvents();
        ok=ui.grab().save(folder+"/ui-levels.png") && ok;
    if(ui.pages->currentIndex()!=3)return false;
    ui.startButton->click();ui.presentLatest();app.processEvents();
        ui.scene->cellClicked({7,7});
        ok=ui.grab().save(folder+"/ui-game.png") && ok;
        ui.demoWinButton->click();app.processEvents();
        ok=ui.grab().save(folder+"/ui-result.png") && ok;
        ui.platformMapButton->click();ui.presentLatest();app.processEvents();
        clickMap(ui.scene,{4,6});
        ui.towerButtons[0]->click();ui.presentLatest();
        ok=ui.grab().save(folder+"/ui-platform-map.png") && ok;
        clickMap(ui.scene,ui.scene->map.platforms->pivot);ui.presentLatest();
        waitForEvents(500);
        ok=ui.grab().save(folder+"/ui-platform-rotated.png") && ok;
        ui.cubeMapButton->click();ui.presentLatest();app.processEvents();
        clickMap(ui.scene,{5,4});
        ui.towerButtons[0]->click();ui.presentLatest();
        waitForEvents(2600);
        ok=ui.grab().save(folder+"/ui-cube-map.png") && ok;
        return ok?0:1;
    }
    return app.exec();
}










