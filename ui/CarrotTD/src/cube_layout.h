#pragma once

#include <QPoint>
#include <QVector>
#include <array>

namespace UiData {
struct CubeLayout {
    static constexpr int side=5;
    static constexpr int size=side*3;
    static constexpr int core=8;
    // Read the outer slots clockwise, starting at top left.
    inline static const std::array<QPoint,9> slotCoords{{
        {0,0},{1,0},{2,0},{2,1},{2,2},{1,2},{0,2},{0,1},{1,1}
    }};
    static int wrap(int value) {return (value%8+8)%8;}
    static QPoint center(int slot) {return slotCoords[slot]*side+QPoint(2,2);}
    static int slotAt(QPointF cell) {
        for(int slot=0;slot<=core;++slot) {
            const auto delta=cell-center(slot);
            if(delta.x()>=-2.5 && delta.x()<2.5 && delta.y()>=-2.5 && delta.y()<2.5)
                return slot;
        }
        return -1;
    }
    static int pieceAt(int slot,int step) {return wrap(slot-step);}
    static QPointF quarterTurn(QPointF point,int step) {
        switch((step%4+4)%4) {
        case 1: return {-point.y(),point.x()};
        case 2: return -point;
        case 3: return {point.y(),-point.x()};
        default: return point;
        }
    }
    static constexpr int linkRoute=2;
    static constexpr int firstDetour=3;
    static constexpr int secondDetour=4;
    static constexpr int routeCount=5;
    using Network=std::array<QVector<QPointF>,routeCount>;

    static const Network& network(int step) {
        constexpr qreal nearEdge=-.05;
        constexpr qreal farEdge=14.05;
        const QPointF goal=center(core);
        // Each phase has two regular routes, a connecting branch, and two perimeter detours.
        static const std::array<Network,8> layouts{{
            Network{{
                {{2,nearEdge},{2,2},{7,2},goal},
                {{farEdge,12},{12,12},{12,7},goal},
                {{2,nearEdge},{2,7},goal},
                {{2,nearEdge},{2,12},{7,12},goal},
                {{farEdge,12},{12,12},{12,2},{7,2},goal}
            }},
            Network{{
                {{farEdge,2},{12,2},{12,7},goal},
                {{12,farEdge},{12,7},goal},
                {{farEdge,2},{7,2},goal},
                {{farEdge,2},{2,2},{2,7},goal},
                {{12,farEdge},{12,12},{2,12},{2,7},goal}
            }},
            Network{{
                {{7,farEdge},goal},
                {{nearEdge,12},{7,12},goal},
                {{nearEdge,12},{2,12},{2,7},goal},
                {{7,farEdge},{7,12},{12,12},{12,7},goal},
                {{nearEdge,12},{2,12},{2,2},{7,2},goal}
            }},
            Network{{
                {{nearEdge,2},{2,2},{2,7},goal},
                {{7,nearEdge},goal},
                {{7,nearEdge},{7,2},{2,2},{2,7},goal},
                {{nearEdge,2},{2,2},{2,12},{7,12},goal},
                {{7,nearEdge},{7,2},{12,2},{12,7},goal}
            }},
            Network{{
                {{farEdge,2},{7,2},goal},
                {{nearEdge,7},goal},
                {{farEdge,2},{12,2},{12,7},goal},
                {{farEdge,2},{12,2},{12,12},{7,12},goal},
                {{nearEdge,7},{2,7},{2,12},{7,12},goal}
            }},
            Network{{
                {{2,nearEdge},{2,7},goal},
                {{12,nearEdge},{12,7},goal},
                {{2,nearEdge},{2,2},{7,2},goal},
                {{2,nearEdge},{2,12},{7,12},goal},
                {{12,nearEdge},{12,12},{7,12},goal}
            }},
            Network{{
                {{farEdge,12},{7,12},goal},
                {{farEdge,2},{7,2},goal},
                {{farEdge,12},{12,12},{12,7},goal},
                {{farEdge,12},{2,12},{2,7},goal},
                {{farEdge,2},{2,2},{2,7},goal}
            }},
            Network{{
                {{nearEdge,12},{2,12},{2,7},goal},
                {{2,nearEdge},{2,7},goal},
                {{2,nearEdge},{2,2},{7,2},goal},
                {{nearEdge,12},{12,12},{12,7},goal},
                {{2,nearEdge},{2,2},{12,2},{12,7},goal}
            }}
        }};
        return layouts[wrap(step)];
    }
    static bool canBuild(QPoint cell) {
        const int slot=slotAt(cell);
        if(slot<0 || slot==core)return false;
        // All routes leave the large tiles' corners clear for fixed tower pads.
        const auto offset=cell-center(slot);
        return qAbs(offset.x())==2 && qAbs(offset.y())==2;
    }
};
}
