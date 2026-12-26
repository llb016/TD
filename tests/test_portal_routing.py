from copy import deepcopy
import unittest
from pathlib import Path

from engine.core import combat, loop
from engine.core.config import ConfigError, _validate_map, _validate_waves, load
from engine.core.entities.bullet import Bullet
from engine.core.portal_path import PortalPath
from engine.core.world import World
from engine.main import Engine
from engine.protocol.snapshot import snapshot


CONFIG_DIR = Path(__file__).resolve().parents[1] / "engine" / "config"


class PortalRoutingTests(unittest.TestCase):
    def setUp(self):
        self.cfg = load(CONFIG_DIR, 2)
        self.cfg["waves"]["first_wave_delay"] = 0  # 本组用例只测传送路线，不等首波准备
        self.world = World.create(2, self.cfg, 0)

    def test_jump_is_zero_distance_and_preserves_overshoot(self):
        route = PortalPath([[(0, 1), (2, 1)], [(7, 6), (9, 6)], [(1, 8), (3, 8)]])
        self.assertEqual(route.length, 6)
        self.assertEqual(route.pos_at(1.75), (2.25, 1.5))
        self.assertEqual(route.pos_at(2), (7.5, 6.5))
        self.assertEqual(route.pos_at(4.25), (1.75, 8.5))
        self.assertEqual(route.pos_at(100), (3.5, 8.5))

    def test_grid_reserves_both_legs_of_both_portals(self):
        for cell in ((0, 8), (9, 1), (11, 8), (8, 8), (12, 1), (16, 4)):
            with self.subTest(cell=cell):
                self.assertEqual(combat.place_tower(self.world, "arrow", cell), (False, "blocked"))
        self.assertTrue(self.world.grid.is_buildable((10, 5)))

    def test_parallel_routes_keep_identity_and_positions_after_teleport(self):
        for _ in range(31):
            loop.tick(self.world)
        self.assertEqual(len(self.world.enemies), 2)
        upper, lower = self.world.enemies[:2]
        self.assertIs(upper.path, self.world.routes["upper"])
        self.assertIs(lower.path, self.world.routes["lower"])
        upper.s, lower.s = 8.99, 7.99
        lower.apply_slow(.6, 2)
        lower_hit = Bullet(self.world.next_id(), 12.5, 1.5, lower.id, 10, 1,
                           path=self.world.path)
        self.world.bullets.append(lower_hit)
        self.world.paused = True
        loop.tick(self.world)
        self.assertEqual((upper.s, lower.s), (8.99, 7.99))
        self.world.paused = False
        loop.tick(self.world)
        by_id = {row[0]: row for row in snapshot(self.world)["enemies"]}
        self.assertGreater(by_id[upper.id][2], 11.5)
        self.assertEqual(by_id[upper.id][3], 8.5)
        self.assertGreater(by_id[lower.id][2], 12.5)
        self.assertEqual(by_id[lower.id][3], 1.5)
        self.assertEqual(lower.slow_factor, .6)
        self.assertLess(lower.hp, lower.max_hp)
        lower.s = lower.path.length - .01
        loop.tick(self.world)
        self.assertEqual(self.world.leaks, 1)
        self.assertNotIn(lower, self.world.enemies)

    def test_configuration_rejects_ambiguous_routes_and_unknown_wave_route(self):
        bad_map = deepcopy(self.cfg["map"])
        bad_map["routes"][1]["legs"][0] = [[0, 8], [0, 1], [9, 1]]
        with self.assertRaisesRegex(ConfigError, "多个出口"):
            _validate_map(bad_map, "map.json")
        bad_map = deepcopy(self.cfg["map"])
        bad_map["routes"][0]["legs"][0] = [[0, 1], [10, 1], [9, 1]]
        with self.assertRaisesRegex(ConfigError, "提前经过"):
            _validate_map(bad_map, "map.json")
        bad_waves = deepcopy(self.cfg["waves"])
        bad_waves["waves"][0]["groups"][0]["route"] = "missing"
        with self.assertRaisesRegex(ConfigError, r"groups\[0\]\.route"):
            _validate_waves(bad_waves, "wave.json", {"grunt", "runner"}, {"upper", "lower"})

    def test_map_protocol_and_restart_preserve_old_level_shape(self):
        engine = Engine(config_dir=CONFIG_DIR)
        messages = []
        engine.emit = messages.append
        engine.handle({"type": "start", "level_id": 2})
        self.assertEqual([m["type"] for m in messages], ["map", "config", "state"])
        self.assertEqual(messages[0]["routes"], self.cfg["map"]["routes"])
        self.assertEqual(messages[0]["end"], [9, 4])
        messages.clear()
        engine.handle({"type": "start", "level_id": 1})
        self.assertNotIn("routes", messages[0])
        self.assertEqual(messages[-1]["tick"], 0)
        self.assertEqual(messages[-1]["enemies"], [])

    def test_portal_level_can_be_won_or_lost(self):
        cfg = deepcopy(self.cfg)
        cfg["map"]["obstacles"] = []
        cfg["waves"]["start_hp"] = 2
        cfg["waves"]["waves"] = [{"groups": [
            {"enemy_type": "grunt", "route": "upper", "count": 2, "interval": 0.5, "delay": 0},
            {"enemy_type": "grunt", "route": "lower", "count": 2, "interval": 0.5, "delay": 0},
        ]}]
        for builds, expected in (((), "LOSE"), (((15, 3), (15, 5)), "WIN")):
            with self.subTest(expected=expected):
                world = World.create(2, cfg, 0)
                for cell in builds:
                    self.assertEqual(combat.place_tower(world, "arrow", cell), (True, ""))
                    world.gold -= 60
                for _ in range(5000):
                    loop.tick(world)
                    world.events.clear()
                    if world.result:
                        break
                self.assertEqual((world.result, world.wave_index), (expected, 1))
