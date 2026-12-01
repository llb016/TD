#pragma once

#include <array>
#include <cstddef>

enum class MonsterKind { Normal, Runner, Frost, Tank, Splitter, Boss, Mini };
struct MonsterSpec {
    const char* name;
    int health;
    double speedFactor;
    double scale;
};
inline constexpr std::array<MonsterSpec,7> monsterSpecs{{
    {"普通怪兽",90,1.,1.},
    {"疾跑怪兽",65,1.55,.93},
    {"冰霜怪兽",90,1.,1.},
    {"高生命怪兽",225,.88,1.18},
    {"分裂怪兽",120,1.,1.10},
    {"首领怪兽",420,.96,1.37},
    {"分裂幼崽",35,1.27,.66},
}};
inline constexpr const MonsterSpec& monsterSpec(MonsterKind kind) {
    return monsterSpecs[static_cast<std::size_t>(kind)];
}
