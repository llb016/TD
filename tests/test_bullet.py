"""L1 · Bullet：追踪推进与命中（D6 追踪必中）。"""

from __future__ import annotations

import sys
import unittest
from pathlib import Path as _FsPath

ROOT = _FsPath(__file__).resolve().parents[1]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

from engine.core.entities.bullet import Bullet  # noqa: E402
from engine.core.entities.enemy import Enemy  # noqa: E402
from engine.core.path import Path  # noqa: E402

PATH = Path([[0, 4], [10, 4]])


def make_target(s, path=PATH, alive=True):
    enemy = Enemy(
        7,
        {"type": "grunt", "hp": 40, "speed": 1.2, "leak_damage": 1, "gold_reward": 8, "armor": 0},
        path=path,
    )
    enemy.s = s
    enemy.alive = alive
    return enemy


class TestInit(unittest.TestCase):
    def test_fields(self) -> None:
        bullet = Bullet(11, 1.0, 2.0, 7, 12.0, 8.0)
        self.assertEqual((bullet.id, bullet.x, bullet.y, bullet.target_id), (11, 1.0, 2.0, 7))
        self.assertEqual((bullet.speed, bullet.damage), (12.0, 8.0))
        self.assertIs(bullet.alive, True)
        self.assertIsNone(bullet.slow)

    def test_optional_slow_payload(self) -> None:
        bullet = Bullet(11, 0.0, 0.0, 7, 10.0, 3.0, slow=(0.6, 1.5))
        self.assertEqual(bullet.slow, (0.6, 1.5))


class TestMove(unittest.TestCase):
    def test_moves_towards_target(self) -> None:
        target = make_target(4.0)  # (4.5, 4.5)
        bullet = Bullet(1, 0.5, 4.5, 7, 10.0, 8.0, path=PATH)
        self.assertFalse(bullet.move(0.1, target))  # 前进 1 格
        self.assertAlmostEqual(bullet.x, 1.5, places=6)
        self.assertAlmostEqual(bullet.y, 4.5, places=6)
        self.assertIs(bullet.alive, True)

    def test_hits_when_within_step(self) -> None:
        target = make_target(1.0)  # (1.5, 4.5)
        bullet = Bullet(1, 0.5, 4.5, 7, 10.0, 8.0, path=PATH)
        self.assertTrue(bullet.move(0.1, target))
        self.assertEqual((bullet.x, bullet.y), target.pos)
        self.assertIs(bullet.alive, False)

    def test_hits_exactly_on_arrival(self) -> None:
        target = make_target(1.0)  # (1.5, 4.5)，距离 1.0
        bullet = Bullet(1, 0.5, 4.5, 7, 10.0, 8.0, path=PATH)
        self.assertTrue(bullet.move(0.1, target))  # 10 * 0.1 == 1.0

    def test_none_target_discards_bullet(self) -> None:
        bullet = Bullet(1, 0.5, 4.5, 7, 10.0, 8.0, path=PATH)
        self.assertFalse(bullet.move(0.1, None))
        self.assertIs(bullet.alive, False)

    def test_dead_target_discards_bullet(self) -> None:
        target = make_target(4.0, alive=False)
        bullet = Bullet(1, 0.5, 4.5, 7, 10.0, 8.0, path=PATH)
        self.assertFalse(bullet.move(0.1, target))
        self.assertIs(bullet.alive, False)

    def test_dead_bullet_stays_dead(self) -> None:
        bullet = Bullet(1, 0.5, 4.5, 7, 10.0, 8.0, path=PATH)
        bullet.alive = False
        self.assertFalse(bullet.move(0.1, make_target(4.0)))

    def test_enemy_without_path_uses_bullet_path(self) -> None:
        target = make_target(1.0, path=None)
        bullet = Bullet(1, 0.5, 4.5, 7, 10.0, 8.0, path=PATH)
        self.assertTrue(bullet.move(0.1, target))

    def test_missing_path_raises(self) -> None:
        target = make_target(1.0, path=None)
        bullet = Bullet(1, 0.5, 4.5, 7, 10.0, 8.0)
        with self.assertRaises(ValueError):
            bullet.move(0.1, target)


if __name__ == "__main__":
    unittest.main()
