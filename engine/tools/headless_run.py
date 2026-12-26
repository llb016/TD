"""Run one headless game, or replay the level-one balance scenarios."""

from __future__ import annotations

import json
import math
import subprocess
import sys

from ..core import combat
from ..core.config import load
from ..core.loop import tick
from ..core.world import World
from ..main import CONFIG_DIR, main

ARROW_CAP = 4


def _route_cells(cfg: dict) -> set:
    """所有路段经过的格子，用于给自动打法挑「能覆盖最多路面」的塔位。"""
    def raster(points):
        cells = set()
        points = [tuple(p) for p in points]
        cells.add(points[0])
        for (x1, y1), (x2, y2) in zip(points, points[1:]):
            x, y = x1, y1
            while x != x2:
                x += 1 if x2 > x1 else -1
                cells.add((x, y))
            while y != y2:
                y += 1 if y2 > y1 else -1
                cells.add((x, y))
        return cells

    map_cfg = cfg["map"]
    if "routes" in map_cfg:
        return set().union(*(raster(leg) for route in map_cfg["routes"] for leg in route["legs"]))
    return raster(map_cfg["path"])


def _play(level: int, mode: str, seed: int = 0):
    """mode: "none" 不建塔 / "bare" 只摆两座不升级的箭塔 / "auto" 会升级、打障碍的自动玩家。"""
    cfg = load(CONFIG_DIR, level)
    world = World.create(level, cfg, seed)
    arrow = next(t for t in cfg["towers"] if t["type"] == "arrow")
    covered = _route_cells(cfg)
    grid = world.grid

    def candidates():
        cells = [(x, y) for y in range(grid.height) for x in range(grid.width)
                 if grid.is_buildable((x, y))]
        reach = arrow["levels"][0]["range"]
        cells.sort(key=lambda c: (-sum(1 for q in covered
                                       if math.hypot(q[0] - c[0], q[1] - c[1]) <= reach), c[1], c[0]))
        return cells

    def build(cell=None):
        if world.gold < arrow["cost"]:
            return False
        cell = cell or next(iter(candidates()), None)
        if cell is None:
            return False
        ok, _ = combat.place_tower(world, "arrow", cell)
        if ok:
            world.gold -= arrow["cost"]
        return ok

    def upgrade():
        options = [t for t in world.towers.values()
                   if t.level < len(t.levels) and t.upgrade_cost <= world.gold]
        if not options:
            return False
        tower = min(options, key=lambda t: (t.level, t.upgrade_cost, t.id))
        ok, _, cost = combat.upgrade_tower(world, tower.id)
        if ok:
            world.gold -= cost
        return ok

    focus_id = None

    def manage_focus():
        nonlocal focus_id
        if mode != "auto":
            return
        if world.enemies:  # 有怪时取消锁障碍，别耽误正事
            if focus_id is not None:
                world.focus.toggle("obstacle", focus_id)
                focus_id = None
            return
        if focus_id is not None and focus_id not in world.focus.obstacles:
            focus_id = None
        if focus_id is not None:
            return
        best = None
        for obstacle in world.focus.obstacles.values():
            if any(math.hypot(cx - (t.cell[0] + .5), cy - (t.cell[1] + .5)) <= t.range
                   for t in world.towers.values() for cx, cy in obstacle.cells()):
                distance = math.hypot(obstacle.pos[0] - 8, obstacle.pos[1] - 5)
                if best is None or distance < best[0]:
                    best = (distance, obstacle)
        if best is not None and world.focus.toggle("obstacle", best[1].id):
            focus_id = best[1].id

    if mode == "bare":
        for cell in ((5, 5), (11, 7)):
            ok, reason = combat.place_tower(world, "arrow", cell)
            if not ok:
                raise RuntimeError(f"cannot place arrow tower at {cell}: {reason}")
            world.gold -= arrow["cost"]
    elif mode == "auto":
        while True:
            arrows = sum(1 for t in world.towers.values() if t.type == "arrow")
            if arrows < ARROW_CAP and world.gold >= arrow["cost"] + 20 and build():
                continue
            if upgrade():
                continue
            break

    events = []
    for _ in range(30 * 1200):
        manage_focus()
        tick(world)
        events.extend(world.events)
        world.events.clear()
        if mode == "auto":
            while True:
                arrows = sum(1 for t in world.towers.values() if t.type == "arrow")
                if arrows < ARROW_CAP and world.gold >= arrow["cost"] + 20 and build():
                    continue
                if upgrade():
                    continue
                break
        if world.phase.value == "over":
            break
    waves = {}
    result = None
    current = 0
    for event in events:
        kind = event["type"]
        if kind == "wave":
            current = event["wave"]
            waves[current] = {"kill": 0, "leak": 0}
        elif kind in ("kill", "leak"):
            # kill / leak 事件不带波次号：按出现顺序归到最近一次 wave 事件
            waves.setdefault(current, {"kill": 0, "leak": 0})[kind] += 1
    if world.phase.value == "over":
        # result 事件由 Engine/main 发出；直接 tick 时用 world 里的结算字段顶上
        result = {"win": world.result == "WIN", "kills": world.kills, "leaks": world.leaks,
                  "gold_left": world.gold, "hp_left": world.hp, "tick": world.tick}
    return world.result or "TIMEOUT", waves, result, world


def regression() -> int:
    cases = (
        ("no towers", "LOSE", "none"),
        ("two bare arrow towers at (5,5)/(11,7)", "LOSE", "bare"),
        ("auto player (upgrades + breaks obstacles)", "WIN", "auto"),
    )
    passed = True
    for name, expected in ((n, e) for n, e, _ in cases):
        mode = next(m for n, _, m in cases if n == name)
        outcome, waves, result, _ = _play(1, mode)
        if result is None:
            print(f"{name}: missing result", file=sys.stderr)
            passed = False
            continue
        print(f"{name}: {outcome} (expected {expected})")
        for index, counts in waves.items():
            print(f"  wave {index}: kills={counts['kill']}, leaks={counts['leak']}")
        print(f"  gold={result['gold_left']}, hp={result['hp_left']}, ticks={result['tick']}")
        # 通关必须打满 6 波；中途判负的允许提前结束
        passed &= outcome == expected and (len(waves) == 6 if outcome == "WIN" else len(waves) >= 1)
    return 0 if passed else 1


def run(argv=None) -> int:
    args = list(sys.argv[1:] if argv is None else argv)
    if args == ["--regression"]:
        return regression()
    return main(["--headless", *args])


if __name__ == "__main__":
    sys.exit(run())
