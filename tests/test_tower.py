"""L1 · Tower：索敌（D6）与升级（§10.1 / K3）。"""

from __future__ import annotations

import sys
import unittest
from pathlib import Path as _FsPath

ROOT = _FsPath(__file__).resolve().parents[1]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

from engine.core.entities.enemy import Enemy  # noqa: E402
from engine.core.entities.tower import Tower  # noqa: E402
from engine.core.path import Path  # noqa: E402

CFG = {
    "type": "arrow",
    "name": "箭塔",
    "cost": 60,
    "projectile_speed": 12.0,
    "effect": {"kind": "single"},
    "levels": [
        {"damage": 8.0, "range": 2.5, "interval": 0.8, "upgrade_cost": 50},
        {"damage": 14.0, "range": 3.0, "interval": 0.7, "upgrade_cost": 80},
        {"damage": 22.0, "range": 3.5, "interval": 0.6, "upgrade_cost": 0},
    ],
}

SLOW_CFG = dict(CFG, type="slow", effect={"kind": "slow", "factor": 0.6, "duration": 1.5})


def make_enemy(entity_id, s, path, alive=True):
    enemy = Enemy(
        entity_id,
        {"type": "grunt", "hp": 40, "speed": 1.2, "leak_damage": 1, "gold_reward": 8, "armor": 0},
        path=path,
    )
    enemy.s = s
    enemy.alive = alive
    return enemy


class TestTowerInit(unittest.TestCase):
    def test_fields_and_level_one_stats(self) -> None:
        tower = Tower(3, CFG, (2, 4))
        self.assertEqual((tower.id, tower.type, tower.cell), (3, "arrow", (2, 4)))
        self.assertEqual(tower.level, 1)
        self.assertEqual(tower.cooldown, 0.0)  # 建成即可开火
        self.assertEqual(tower.invested, 60)
        self.assertEqual((tower.damage, tower.range, tower.interval), (8.0, 2.5, 0.8))
        self.assertEqual(tower.upgrade_cost, 50)

    def test_cell_center(self) -> None:
        self.assertEqual(Tower(1, CFG, (2, 4)).pos, (2.5, 4.5))
        self.assertEqual(Tower(1, CFG, [7, 1]).pos, (7.5, 1.5))

    def test_effect_and_projectile_speed(self) -> None:
        tower = Tower(1, SLOW_CFG, (0, 0))
        self.assertEqual(tower.effect["kind"], "slow")
        self.assertEqual(tower.projectile_speed, 12.0)


class TestTargeting(unittest.TestCase):
    def setUp(self) -> None:
        # 横直线 y=4，塔在 (0,4) → 塔中心 (0.5, 4.5)
        self.path = Path([[0, 4], [10, 4]])
        self.tower = Tower(1, CFG, (0, 4), path=self.path)

    def test_picks_furthest_along_path(self) -> None:
        near = make_enemy(1, 1.0, self.path)
        far = make_enemy(2, 2.0, self.path)
        self.assertIs(self.tower.target([near, far]), far)
        self.assertIs(self.tower.target([far, near]), far)

    def test_inside_range_is_targeted(self) -> None:
        inside = make_enemy(1, 2.0, self.path)  # (2.5, 4.5)，距离 2.0 <= 2.5
        self.assertIs(self.tower.target([inside]), inside)

    def test_exact_range_is_inclusive(self) -> None:
        # 距离正好 2.5：s 使 x = 0.5 + 2.5 = 3.0 → s = 2.5
        exact = make_enemy(1, 2.5, self.path)  # (3.0, 4.5)，距离 2.5
        self.assertAlmostEqual(exact.pos[0] - self.tower.pos[0], 2.5, places=9)
        self.assertIs(self.tower.target([exact]), exact)

    def test_out_of_range_is_ignored(self) -> None:
        far = make_enemy(1, 4.0, self.path)  # (4.5,4.5)，距离 4.0 > 2.5
        self.assertIsNone(self.tower.target([far]))

    def test_dead_enemies_ignored(self) -> None:
        dead = make_enemy(1, 1.0, self.path, alive=False)
        live = make_enemy(2, 0.5, self.path)
        self.assertIs(self.tower.target([dead, live]), live)
        self.assertIsNone(self.tower.target([dead]))

    def test_enemy_at_end_of_path_ignored(self) -> None:
        finished = make_enemy(1, self.path.length, self.path)
        self.assertIsNone(self.tower.target([finished]))

    def test_no_enemies(self) -> None:
        self.assertIsNone(self.tower.target([]))

    def test_enemy_without_path_uses_tower_path(self) -> None:
        enemy = make_enemy(1, 1.0, None)
        self.assertIs(self.tower.target([enemy]), enemy)


class TestUpgrade(unittest.TestCase):
    def test_upgrade_bumps_level_and_stats(self) -> None:
        tower = Tower(1, CFG, (0, 0))
        self.assertTrue(tower.upgrade())
        self.assertEqual(tower.level, 2)
        self.assertEqual((tower.damage, tower.range, tower.interval), (14.0, 3.0, 0.7))
        self.assertEqual(tower.upgrade_cost, 80)

    def test_upgrade_keeps_cooldown(self) -> None:
        tower = Tower(1, CFG, (0, 0))
        tower.cooldown = 0.5
        tower.upgrade()
        self.assertEqual(tower.cooldown, 0.5)

    def test_max_level_returns_false(self) -> None:
        tower = Tower(1, CFG, (0, 0))
        tower.upgrade()
        tower.upgrade()
        self.assertEqual(tower.level, 3)
        self.assertFalse(tower.upgrade())
        self.assertEqual(tower.level, 3)
        self.assertEqual(tower.upgrade_cost, 0)


if __name__ == "__main__":
    unittest.main()
