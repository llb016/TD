#include "level.h"
#include <QLineF>

QRectF Level::rect(QPoint cell) {
    return {qreal(left + tile*cell.x()), qreal(top + tile*cell.y()), tile, tile};
}
QPointF Level::center(QPoint cell) { return rect(cell).center(); }
bool Level::contains(QPoint c) {
    return c.x() >= 0 && c.x() < cols && c.y() >= 0 && c.y() < rows;
}
QPainterPath Level::lane(const QVector<QPoint>& cells) {
    QPainterPath p(center(cells.first()));
    for (int i=1; i+1<cells.size(); ++i) {
        auto b=center(cells[i]);
        QLineF prev(b,center(cells[i-1])), next(b,center(cells[i+1]));
        prev.setLength(turnRadius); next.setLength(turnRadius);
        p.lineTo(prev.p2());
        p.quadTo(b,next.p2());
    }
    p.lineTo(center(cells.last()));
    return p;
}
QPainterPath Level::addRoad(const QVector<QPoint>& cells) {
    for (int i=1; i<cells.size(); ++i) {
        auto c=cells[i-1], b=cells[i];
        const QPoint step{(b.x()>c.x())-(b.x()<c.x()),(b.y()>c.y())-(b.y()<c.y())};
        for (;;) {
            reserved[c.y()*cols+c.x()]=true;
            if (c==b) break;
            c+=step;
        }
    }
    auto p=lane(cells);
    roads.append(p);
    return p;
}
Level::Level() {
    routes[0]={{addRoad({gates[0],in[0]}),addRoad({out[0],{17,8},{17,4},goal})},0};
    routes[1]={{addRoad({gates[1],in[1]}),addRoad({out[1],{17,1},{17,4},goal})},1};
    routes[2]={{addRoad({gates[0],{4,1},{4,4},goal})},-1};
    routes[3]={{addRoad({gates[1],{3,8},{3,6},{9,6},goal})},-1};
    // Both portal exits can take the right branch down to the lower road.
    routes[4]={{routes[0].parts[0],addRoad({out[0],{17,8},{17,4},{14,4},{14,6},{9,6},goal})},0};
    routes[5]={{routes[1].parts[0],addRoad({out[1],{17,1},{17,4},{14,4},{14,6},{9,6},goal})},1};
    // Decide at the last shared point, just before the rounded turn begins.
    routes[0].forks[0]={0,2,4*tile-turnRadius};
    routes[1].forks[0]={1,3,3*tile-turnRadius};
    for(int i=0;i<2;++i) {
        const auto prefix=lane({out[i],{17,i==0?8:1},{17,4},{14,4}});
        routes[i].forks[1]={2,4+i,prefix.length()-turnRadius};
    }
    // A tight inside corner can visibly touch the neighboring diagonal tile.
    QPainterPathStroker edge;
    edge.setWidth(55);
    edge.setCapStyle(Qt::RoundCap);
    QPainterPath footprint;
    for (const auto& r:roads) footprint=footprint.united(edge.createStroke(r));
    for (int y=0;y<rows;++y)
        for(int x=0;x<cols;++x)
            if (footprint.intersects(rect({x,y}).adjusted(3,3,-3,-3))) reserved[y*cols+x]=true;
}
bool Level::buildable(QPoint c) const {
    return contains(c) && !reserved[c.y()*cols+c.x()];
}
