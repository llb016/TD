"""Advance the wave schedule in simulation time."""

from __future__ import annotations

from .entities.enemy import Enemy
from ..protocol import events

INTERMISSION = 3.0
EPSILON = 1e-9


def request_wave(world, index: int) -> bool:
    total = len(world.cfg["waves"]["waves"])
    if (world.wave_active or world.wave_requested
            or index != world.wave_index + 1 or index > total):
        return False
    world.wave_requested = True
    return True


def start_wave(world, index: int | None = None) -> bool:
    next_index = world.wave_index + 1
    schedule = world.cfg["waves"]["waves"]
    if (world.wave_active or next_index > len(schedule)
            or index not in (None, next_index)):
        return False

    world.wave_requested = False
    world.wave_index = next_index
    world.wave_active = True
    world.wave_elapsed = 0.0
    world.intermission = 0.0
    world.group_spawned = [0] * len(schedule[next_index - 1]["groups"])
    world.emit(events.wave(world.tick, next_index, len(schedule)))
    return True


def advance(world, dt: float) -> None:
    schedule = world.cfg["waves"]["waves"]
    if not world.wave_active:
        if world.wave_index == len(schedule):
            return
        if not world.wave_requested:
            # 首波前等待 first_wave_delay（布防/发育期），波间等待 INTERMISSION
            wait = getattr(world, "first_wave_delay", 0.0) if not world.wave_index else INTERMISSION
            world.intermission += dt
            if world.intermission + EPSILON < wait:
                return
        start_wave(world)

    groups = schedule[world.wave_index - 1]["groups"]
    for index, group in enumerate(groups):
        while world.group_spawned[index] < group["count"]:
            due = group["delay"] + world.group_spawned[index] * group["interval"]
            if due > world.wave_elapsed + EPSILON:
                break
            cfg = world.enemy_types[group["enemy_type"]]
            path = world.routes[group["route"]] if "route" in group else world.path
            world.enemies.append(Enemy(world.next_id(), cfg, path))
            world.group_spawned[index] += 1

    world.wave_elapsed += dt
    if not world.enemies and all(
        spawned == group["count"] for spawned, group in zip(world.group_spawned, groups)
    ):
        world.wave_active = False
