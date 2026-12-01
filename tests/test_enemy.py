"""L1 · Enemy：沿路前进、漏怪判定、受伤与减速（CONTRACT D2 / K4 / K5）。"""

from __future__ import annotations

import sys
import unittest
from pathlib import Path as _FsPath
from types import SimpleNamespace

ROOT = _FsPath(__file__).resolve().parents[1]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

from engine.core.entities.enemy import Enemy  # noqa: E402

DT = 1.0 / 30.0
PATH = SimpleNamespace(length=25.0)


def make_enemy(**overrides):
    cfg = {
        "type": "grunt",
        "hp": 40.0,
        "speed": 1.2,
        "leak_damage": 1,
        "gold_reward": 8,
        "armor": 0.0,
    }
    cfg.update(overrides)
    return Enemy(7, cfg)


class TestInitAndMove(unittest.TestCase):
    def test_fields_from_config(self) -> None:
        enemy = make_enemy()
        self.assertEqual(enemy.id, 7)
        self.assertEqual(enemy.type, "grunt")
        self.assertEqual(enemy.hp, 40.0)
        self.assertEqual(enemy.max_hp, 40.0)
        self.assertEqual((enemy.s, enemy.alive), (0.0, True))
        self.assertEqual((enemy.leak_damage, enemy.gold_reward, enemy.armor), (1, 8, 0.0))

    def test_one_second_of_small_steps(self) -> None:
        enemy = make_enemy()
        for _ in range(30):
            self.assertTrue(enemy.step(DT, PATH))
        self.assertAlmostEqual(enemy.s, 1.2, places=6)

    def test_dead_enemy_does_not_move(self) -> None:
        enemy = make_enemy()
        enemy.alive = False
        self.assertFalse(enemy.step(DT, PATH))
        self.assertEqual(enemy.s, 0.0)


class TestLeak(unittest.TestCase):
    def test_reaching_end_reports_leak_but_stays_alive(self) -> None:
        enemy = make_enemy(speed=10.0)
        path = SimpleNamespace(length=1.0)
        self.assertTrue(enemy.step(DT, path))  # 10 * 1/30 ≈ 0.33，仍在路上
        self.assertFalse(enemy.step(0.2, path))  # 累计 2.33 > 1.0，抵达终点
        self.assertEqual(enemy.s, 1.0)
        self.assertIs(enemy.alive, True)

    def test_s_is_clamped_to_length(self) -> None:
        enemy = make_enemy(speed=100.0)
        path = SimpleNamespace(length=2.5)
        enemy.step(DT, path)
        self.assertEqual(enemy.s, 2.5)


class TestDamage(unittest.TestCase):
    def test_fatal_damage_kills(self) -> None:
        enemy = make_enemy()
        enemy.take_damage(100)
        self.assertIs(enemy.alive, False)
        self.assertEqual(enemy.hp, 0.0)

    def test_armor_absorbs_damage(self) -> None:
        enemy = make_enemy(armor=5)
        enemy.take_damage(8)
        self.assertAlmostEqual(enemy.hp, 37.0, places=6)
        self.assertIs(enemy.alive, True)

    def test_damage_below_armor_is_zero(self) -> None:
        enemy = make_enemy(armor=5)
        enemy.take_damage(3)
        self.assertAlmostEqual(enemy.hp, 40.0, places=6)

    def test_partial_damage_keeps_alive(self) -> None:
        enemy = make_enemy()
        enemy.take_damage(10)
        self.assertAlmostEqual(enemy.hp, 30.0, places=6)
        self.assertIs(enemy.alive, True)


class TestPosition(unittest.TestCase):
    def test_pos_comes_from_path(self) -> None:
        from engine.core.path import Path

        path = Path([[0, 4], [10, 4]])
        enemy = Enemy(7, {"type": "grunt", "hp": 40, "speed": 1.2}, path=path)
        self.assertEqual(enemy.pos, (0.5, 4.5))
        enemy.s = 3.0
        self.assertEqual(enemy.pos, (3.5, 4.5))

    def test_pos_without_path_raises(self) -> None:
        with self.assertRaises(ValueError):
            _ = make_enemy().pos


class TestSlow(unittest.TestCase):
    def test_slow_merges_to_strongest_factor_and_longest_duration(self) -> None:
        enemy = make_enemy()
        enemy.apply_slow(0.6, 1.5, 0.0)
        enemy.apply_slow(0.4, 1.0, 0.0)
        self.assertAlmostEqual(enemy.slow_factor, 0.4, places=6)
        self.assertAlmostEqual(enemy.slow_remaining, 1.5, places=6)
        self.assertAlmostEqual(enemy.slow_until, 1.5, places=6)

    def test_slow_slows_movement(self) -> None:
        enemy = make_enemy()
        enemy.apply_slow(0.5, 10.0, 0.0)
        enemy.step(1.0, PATH)
        self.assertAlmostEqual(enemy.s, 0.6, places=6)

    def test_slow_expires_after_duration(self) -> None:
        enemy = make_enemy()
        enemy.apply_slow(0.5, 0.1, 0.0)
        enemy.step(0.05, PATH)
        self.assertAlmostEqual(enemy.slow_factor_now, 0.5, places=6)
        enemy.step(0.06, PATH)
        self.assertEqual(enemy.slow_factor_now, 1.0)

    def test_weak_slow_does_not_override_strong_one(self) -> None:
        enemy = make_enemy()
        enemy.apply_slow(0.4, 1.0, 0.0)
        enemy.apply_slow(0.9, 5.0, 0.0)
        self.assertAlmostEqual(enemy.slow_factor, 0.4, places=6)
        self.assertAlmostEqual(enemy.slow_remaining, 5.0, places=6)

    def test_no_multiplicative_stacking(self) -> None:
        enemy = make_enemy()
        enemy.apply_slow(0.5, 1.0, 0.0)
        enemy.apply_slow(0.5, 1.0, 0.0)
        self.assertAlmostEqual(enemy.slow_factor_now, 0.5, places=6)

    def test_ineffective_slow_ignored(self) -> None:
        enemy = make_enemy()
        enemy.apply_slow(1.0, 2.0, 0.0)
        enemy.apply_slow(0.5, 0.0, 0.0)
        self.assertEqual(enemy.slow_factor_now, 1.0)


if __name__ == "__main__":
    unittest.main()
