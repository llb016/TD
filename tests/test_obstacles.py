"""可破坏障碍物、首波准备时间、波次总数快照（CONTRACT §3.1 / §3.2 / §4.1 / K2）。"""

from __future__ import annotations

import copy
import json
import shutil
import tempfile
import unittest
from pathlib import Path

from engine.core import combat
from engine.core.config import ConfigError, load
from engine.core.loop import DT, tick
from engine.core.waves import request_wave
from engine.core.world import Phase, World
from engine.protocol.snapshot import snapshot

ROOT = Path(__file__).resolve().parents[1]
CONFIG_DIR = ROOT / "engine" / "config"

TOWER = {
    "type": "arrow", "cost": 10, "projectile_speed": 0, "effect": {"kind": "single"},
    "levels": [{"range": 3, "damage": 100, "interval": 0.1, "upgrade_cost": 0}],
}
ENEMY = {"type": "grunt", "hp": 10, "speed": 0.1, "leak_damage": 1, "gold_reward": 0}


def make_world(obstacles, *, waves=None, gold=100):
    cfg = {
        "map": {"id": 1, "name": "t", "grid": {"width": 8, "height": 6},
                "path": [(0, 0), (7, 0)], "blocked": [], "obstacles": obstacles},
        "towers": [TOWER], "enemies": [ENEMY],
        "waves": {"start_gold": gold, "start_hp": 20, "first_wave_delay": 0,
                  "waves": waves or [{"groups": [{"enemy_type": "grunt", "count": 1,
                                                  "interval": 1.0, "delay": 0}]}]},
    }
    return World.create(1, cfg)


class ObstacleConfigTests(unittest.TestCase):
    def setUp(self):
        self.dir = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, self.dir, True)
        for path in CONFIG_DIR.glob("*.json"):
            shutil.copy(path, self.dir / path.name)

    def patch_map(self, mutate):
        path = self.dir / "map.json"
        data = json.loads(path.read_text(encoding="utf-8"))
        mutate(data)
        path.write_text(json.dumps(data, ensure_ascii=False), encoding="utf-8")

    def test_shipped_maps_have_obstacles_on_buildable_cells(self):
        for level in (1, 2):
            map_cfg = load(self.dir, level)["map"]
            self.assertEqual(len(map_cfg["obstacles"]), 4)
            self.assertTrue(all(o["hp"] > 0 and o["gold"] >= 0 for o in map_cfg["obstacles"]))
            world = World.create(level, load(self.dir, level))
            self.assertEqual(len(world.focus.obstacles), 4)
            for obstacle in world.focus.obstacles.values():
                self.assertFalse(any(world.grid.is_buildable(c) for c in obstacle.cells()))

    def test_obstacle_on_path_rejected(self):
        self.patch_map(lambda d: d["obstacles"].append({"cell": [3, 4], "hp": 10, "gold": 1}))
        with self.assertRaises(ConfigError) as ctx:
            load(self.dir, 1)
        self.assertIn("obstacles[4]", str(ctx.exception))
        self.assertIn("重叠", str(ctx.exception))

    def test_obstacle_out_of_bounds_rejected(self):
        self.patch_map(lambda d: d["obstacles"].append({"cell": [15, 9], "size": [2, 1], "hp": 10}))
        with self.assertRaises(ConfigError) as ctx:
            load(self.dir, 1)
        self.assertIn("超出地图", str(ctx.exception))

    def test_obstacles_cannot_overlap_each_other(self):
        self.patch_map(lambda d: d["obstacles"].append({"cell": [4, 3], "hp": 10}))
        with self.assertRaises(ConfigError) as ctx:
            load(self.dir, 1)
        self.assertIn("重叠", str(ctx.exception))

    def test_unknown_kind_and_non_positive_hp_rejected(self):
        self.patch_map(lambda d: d["obstacles"][0].update(kind="lava"))
        with self.assertRaises(ConfigError) as ctx:
            load(self.dir, 1)
        self.assertIn("kind", str(ctx.exception))
        self.patch_map(lambda d: (d["obstacles"][0].update(kind="rock"), d["obstacles"][0].update(hp=0)))
        with self.assertRaises(ConfigError) as ctx:
            load(self.dir, 1)
        self.assertIn("hp", str(ctx.exception))


class ObstacleGameplayTests(unittest.TestCase):
    def test_obstacle_blocks_build_and_snapshot_exposes_kind_and_gold(self):
        world = make_world([{"cell": [2, 1], "size": [1, 1], "kind": "tree", "hp": 30, "gold": 25}])
        self.assertEqual(combat.place_tower(world, "arrow", (2, 1)), (False, "occupied"))
        state = snapshot(world)
        self.assertEqual(state["total_waves"], 1)
        self.assertEqual(len(state["obstacles"]), 1)
        obstacle = state["obstacles"][0]
        self.assertEqual((obstacle["cell"], obstacle["size"], obstacle["kind"], obstacle["gold"]),
                         ([2, 1], [1, 1], "tree", 25))

    def test_destroying_obstacle_frees_cell_and_pays_gold_once(self):
        world = make_world([{"cell": [2, 1], "size": [1, 1], "kind": "well", "hp": 30, "gold": 25}])
        obstacle = next(iter(world.focus.obstacles.values()))
        self.assertTrue(combat.place_tower(world, "arrow", (1, 1))[0])
        self.assertTrue(world.focus.toggle("obstacle", obstacle.id))
        gold_before = world.gold
        for _ in range(3):
            tick(world)
        self.assertNotIn(obstacle.id, world.focus.obstacles)
        self.assertEqual(world.gold, gold_before + 25)
        destroyed = [e for e in world.events if e["type"] == "obstacle_destroyed"]
        self.assertEqual(len(destroyed), 1)
        self.assertEqual((destroyed[0]["kind"], destroyed[0]["gold"]), ("well", 25))
        self.assertEqual([e for e in world.events if e["type"] == "gold"],
                         [{"type": "gold", "tick": destroyed[0]["tick"], "delta": 25,
                           "total": gold_before + 25}])
        self.assertIsNone(world.focus.locked)
        self.assertTrue(world.grid.is_buildable((2, 1)))
        self.assertEqual(combat.place_tower(world, "arrow", (2, 1)), (True, ""))
        # 再跑若干帧也不会重复入账
        for _ in range(10):
            tick(world)
        self.assertEqual(world.gold, gold_before + 25)

    def test_zero_gold_obstacle_still_reports_destroyed(self):
        world = make_world([{"cell": [2, 1], "size": [1, 1], "kind": "rock", "hp": 10, "gold": 0}])
        obstacle = next(iter(world.focus.obstacles.values()))
        world.focus.toggle("obstacle", obstacle.id)
        combat.place_tower(world, "arrow", (1, 1))
        gold_before = world.gold
        for _ in range(3):
            tick(world)
        self.assertEqual(world.gold, gold_before)
        self.assertEqual([e["type"] for e in world.events].count("obstacle_destroyed"), 1)
        self.assertNotIn("gold", [e["type"] for e in world.events])


class FirstWaveDelayTests(unittest.TestCase):
    def cfg(self):
        return copy.deepcopy(load(CONFIG_DIR, 1))

    def test_first_wave_waits_for_delay_then_starts(self):
        cfg = self.cfg()
        cfg["waves"]["first_wave_delay"] = 2.0
        cfg["waves"]["waves"] = [{"groups": [{"enemy_type": "grunt", "count": 1,
                                              "interval": 1.0, "delay": 0}]}]
        world = World.create(1, cfg)
        self.assertEqual(world.wave_index, 0)
        for _ in range(59):
            tick(world)
        self.assertEqual(world.wave_index, 0)
        self.assertEqual(world.wave_active, False)
        self.assertEqual(world.enemies, [])
        tick(world)
        self.assertEqual(world.wave_index, 1)
        self.assertEqual(len(world.enemies), 1)
        self.assertEqual(world.events[0]["type"], "wave")

    def test_next_wave_command_skips_prep_time(self):
        cfg = self.cfg()
        cfg["waves"]["first_wave_delay"] = 30.0
        world = World.create(1, cfg)
        for _ in range(10):
            tick(world)
        self.assertEqual(world.wave_index, 0)
        self.assertTrue(request_wave(world, 1))
        tick(world)
        self.assertEqual(world.wave_index, 1)

    def test_pause_does_not_consume_prep_time(self):
        cfg = self.cfg()
        cfg["waves"]["first_wave_delay"] = 1.0
        world = World.create(1, cfg)
        world.paused = True
        for _ in range(60):
            tick(world)
        self.assertEqual(world.wave_index, 0)
        world.paused = False
        for _ in range(int(1.0 / DT) + 1):
            tick(world)
        self.assertEqual(world.wave_index, 1)

    def test_zero_delay_keeps_old_behaviour(self):
        cfg = self.cfg()
        cfg["waves"]["first_wave_delay"] = 0
        world = World.create(1, cfg)
        tick(world)
        self.assertEqual(world.wave_index, 1)


if __name__ == "__main__":
    unittest.main()
