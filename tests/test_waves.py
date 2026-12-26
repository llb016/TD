"""Regression coverage for the L2 simulation schedule."""

import unittest

from engine.core.loop import DT, tick
from engine.core.world import Phase, World
from engine.core.waves import request_wave
from engine.core.config import load
from engine.main import CONFIG_DIR, Engine


class TestWaves(unittest.TestCase):
    def setUp(self):
        cfg = load(CONFIG_DIR)
        cfg["waves"]["first_wave_delay"] = 0  # 这组用例只测波次本身，首波准备另测
        cfg["waves"]["waves"] = [
            {"groups": [
                {"enemy_type": "grunt", "count": 2, "delay": 0, "interval": DT * 2},
                {"enemy_type": "runner", "count": 1, "delay": DT, "interval": DT},
            ]},
            {"groups": [{"enemy_type": "grunt", "count": 1, "delay": DT, "interval": DT}]},
        ]
        self.world = World.create(1, cfg)

    def clear_wave(self):
        for _ in range(3):
            tick(self.world)
        self.world.enemies.clear()
        tick(self.world)

    def test_parallel_groups_and_first_tick(self):
        for expected in (["grunt"], ["grunt", "runner"], ["grunt", "runner", "grunt"]):
            tick(self.world)
            self.assertEqual([enemy.type for enemy in self.world.enemies], expected)
        self.assertEqual(self.world.events, [{"type": "wave", "tick": 1, "wave": 1, "total": 2}])

    def test_intermission_and_pause(self):
        self.clear_wave()
        self.world.paused = True
        tick(self.world)
        self.assertEqual(self.world.tick, 4)
        self.world.paused = False
        for _ in range(89):
            tick(self.world)
        self.assertEqual(self.world.wave_index, 1)
        tick(self.world)
        self.assertEqual(self.world.wave_index, 2)
        self.assertEqual(self.world.enemies, [])
        self.assertEqual(self.world.phase, Phase.RUNNING)
        tick(self.world)
        self.assertEqual(len(self.world.enemies), 1)

    def test_manual_wave_cannot_overlap_or_skip(self):
        self.assertFalse(request_wave(self.world, 2))
        tick(self.world)
        self.assertFalse(request_wave(self.world, 2))
        self.world.enemies.clear()
        tick(self.world)
        tick(self.world)
        self.world.enemies.clear()
        tick(self.world)
        self.assertTrue(request_wave(self.world, 2))
        self.assertFalse(request_wave(self.world, 2))
        tick(self.world)
        self.assertEqual(self.world.wave_index, 2)

    def test_lethal_leak_is_settled_once(self):
        tick(self.world)
        self.world.enemies[0].s = self.world.path.length
        self.world.hp = 1
        tick(self.world)
        tick(self.world)
        self.assertEqual((self.world.leaks, self.world.kills, self.world.hp), (1, 0, 0))
        self.assertEqual((self.world.phase, self.world.result, self.world.tick), (Phase.OVER, "LOSE", 2))


class TestDriver(unittest.TestCase):
    def test_commands_and_speed_share_one_frame(self):
        engine = Engine()
        messages = []
        engine.emit = messages.append
        engine.handle({"type": "start", "level_id": 1})
        engine.handle({"type": "pause"})
        engine.handle({"type": "place_tower", "tower_type": "arrow", "cell": (5, 5)})
        engine._step_and_emit()
        self.assertEqual(messages[-1]["gold"], 140)  # 200 起始金币 - 60 箭塔
        self.assertEqual(messages[-1]["tick"], 0)
        self.assertFalse(any(msg["type"] == "gold" for msg in messages))
        engine.handle({"type": "resume"})
        engine.handle({"type": "set_speed", "value": 3})
        engine._step_and_emit()
        self.assertEqual(messages[-1]["tick"], 3)
        self.assertEqual([msg["tick"] for msg in messages if msg["type"] == "gold"], [1])
