#pragma once
#include <array>

struct TowerSpec {
    const char* image;
    const char* name;
    // Prices for installation, level 2 and level 3 respectively.
    std::array<int,3> costs;
};
inline constexpr std::array<TowerSpec,4> towerSpecs{{
    {"bottle","瓶子炮",{100,140,200}},
    {"fan","风扇",{130,170,230}},
    {"sun","太阳花",{160,200,270}},
    {"moon","月亮",{180,230,300}}
}};
inline constexpr int openingGold=500, killReward=25;
struct Tower {
    int kind=-1, level=0;
    bool placed() const {return kind>=0;}
    int refund() const {return placed()?towerSpecs[kind].costs[0]*60/100:0;}
};
