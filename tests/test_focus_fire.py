import json
import subprocess
import sys
import unittest
from pathlib import Path

from engine.core.combat import place_tower
from engine.core.entities.bullet import Bullet
from engine.core.entities.enemy import Enemy
from engine.core.entities.tower import Tower
from engine.core.world import World
from engine.protocol import commands
from engine.protocol.snapshot import snapshot

from engine.core.focus_fire import FocusFire, TargetRef

ROOT = Path(__file__).resolve().parents[1]


TOWER = {
    "type": "arrow", "cost": 50, "projectile_speed": 15,
    "levels": [{"range": 3, "damage": 12, "interval": 0.8, "upgrade_cost": 0}],
}
ENEMY = {"type": "grunt", "hp": 40, "speed": 1}


class FocusFireTests(unittest.TestCase):
    def setUp(self):
        self.world = World.create(1, {
            "map": {"grid": {"width": 10, "height": 6},
                    "path": [(0, 0), (9, 0)], "blocked": [(8, 4)]},
            "waves": {"start_gold": 150, "start_hp": 20},
            "enemies": [ENEMY], "towers": [TOWER],
        })
        self.lock = FocusFire(self.world)
        self.tower = Tower(self.world.next_id(), TOWER, (1, 1), path=self.world.path)
        self.near = self.enemy_at(1)
        self.ahead = self.enemy_at(3)

    def enemy_at(self, distance):
        enemy = Enemy(self.world.next_id(), ENEMY, path=self.world.path)
        enemy.s = distance
        self.world.enemies.append(enemy)
        return enemy

    def fire(self, tower=None):
        tower = tower or self.tower
        target = self.lock.target_for(tower)
        return Bullet(self.world.next_id(), *tower.pos, target.id,
                      tower.projectile_speed, tower.damage, path=self.world.path)

    def impact(self, bullet):
        target = self.lock.projectile_targets().get(bullet.target_id)
        if bullet.move(1, target):
            target.take_damage(bullet.damage)
            return target
        return None

    def test_without_click_uses_original_targeting_even_with_obstacles(self):
        obstacle = self.lock.add_obstacle((2, 1), 20)
        tied = self.enemy_at(self.ahead.s)
        self.enemy_at(8)  # Further along the path, but outside the tower's range.
        self.assertIsNone(self.lock.locked)
        self.assertIs(self.lock.target_for(self.tower), self.tower.target(self.world.enemies))
        self.assertIs(self.impact(self.fire()), self.ahead)
        self.assertEqual(tied.hp, 40)
        self.assertEqual(obstacle.hp, 20)
        self.ahead.take_damage(100)
        tied.take_damage(100)
        self.assertIs(self.lock.target_for(self.tower), self.near)
        self.near.take_damage(100)
        self.assertIsNone(self.lock.target_for(self.tower))

    def test_enemy_click_and_repeat_switches_between_manual_and_auto_fire(self):
        self.assertIs(self.lock.target_for(self.tower), self.ahead)
        self.assertTrue(self.lock.toggle("enemy", self.near.id))
        self.assertIs(self.impact(self.fire()), self.near)
        self.assertEqual(self.near.hp, 28)
        self.assertEqual(self.ahead.hp, 40)
        self.assertTrue(self.lock.toggle("enemy", self.near.id))
        self.assertIsNone(self.lock.locked)
        self.assertIs(self.impact(self.fire()), self.ahead)

    def test_obstacle_click_routes_existing_projectiles_and_releases_footprint(self):
        obstacle = self.lock.add_obstacle((2, 1), 20, (2, 2))
        self.assertEqual(obstacle.pos, (3, 2))
        self.assertEqual(place_tower(self.world, "arrow", (3, 2)), (False, "occupied"))
        self.assertTrue(self.lock.toggle("obstacle", obstacle.id))
        bullet = self.fire()
        self.assertTrue(self.lock.toggle("obstacle", obstacle.id))
        self.assertIs(self.lock.target_for(self.tower), self.ahead)
        self.assertIs(self.impact(bullet), obstacle)
        self.assertEqual(obstacle.hp, 8)
        self.assertTrue(self.lock.toggle("obstacle", obstacle.id))
        self.assertIs(self.impact(self.fire()), obstacle)
        self.lock.cleanup()
        self.assertIsNone(self.lock.locked)
        self.assertNotIn(obstacle.id, self.lock.projectile_targets())
        self.assertTrue(all(self.world.grid.is_buildable(cell) for cell in obstacle.cells()))
        self.assertEqual(place_tower(self.world, "arrow", (3, 2)), (True, ""))

    def test_switching_and_out_of_range_towers(self):
        obstacle = self.lock.add_obstacle((6, 1), 20)
        far_tower = Tower(self.world.next_id(), TOWER, (6, 4), path=self.world.path)
        self.assertTrue(self.lock.toggle("enemy", self.near.id))
        self.assertTrue(self.lock.toggle("obstacle", obstacle.id))
        self.assertIs(self.lock.target_for(self.tower), self.ahead)
        self.assertIs(self.lock.target_for(far_tower), obstacle)  # exactly on range boundary
        self.assertFalse(self.lock.toggle("enemy", obstacle.id))
        self.assertFalse(self.lock.toggle("enemy", 999))
        self.assertEqual(self.lock.locked, TargetRef("obstacle", obstacle.id))

    def test_dead_and_leaked_enemies_clear_the_lock(self):
        self.lock.toggle("enemy", self.near.id)
        shot = self.fire()
        self.near.take_damage(100)
        self.assertIsNone(self.lock.locked)
        self.assertIsNone(self.impact(shot))
        self.assertFalse(shot.alive)
        self.lock.toggle("enemy", self.ahead.id)
        self.ahead.s = self.world.path.length
        self.assertIsNone(self.lock.locked)
        self.assertIsNone(self.lock.target_for(self.tower))

    def test_illegal_obstacle_leaves_grid_unchanged(self):
        for cell, size in [((1, 0), (2, 1)), ((7, 4), (2, 1)), ((9, 5), (2, 1))]:
            with self.assertRaises(ValueError):
                self.lock.add_obstacle(cell, 20, size)
        with self.assertRaises(ValueError):
            self.lock.add_obstacle((1, 1), float("nan"))
        self.assertEqual(self.world.grid.occupied, {})
        self.assertEqual(self.lock.obstacles, {})


class FocusFireProtocolTests(unittest.TestCase):
    """toggle_focus 指令解析、快照扩展字段与 stdio 集成。"""

    def test_parse_toggle_focus(self):
        cmd = commands.parse('{"type":"toggle_focus","target_kind":"enemy","target_id":12}')
        self.assertEqual(cmd, {"type": "toggle_focus", "target_kind": "enemy", "target_id": 12})
        for bad in (
            '{"type":"toggle_focus","target_kind":"tower","target_id":1}',
            '{"type":"toggle_focus","target_kind":"enemy","target_id":0}',
            '{"type":"toggle_focus","target_kind":"enemy","target_id":true}',
            '{"type":"toggle_focus","target_kind":"enemy"}',
        ):
            with self.assertRaises(commands.CommandError):
                commands.parse(bad)

    def test_snapshot_exposes_lock_and_obstacles(self):
        world = World.create(1, {
            "map": {"grid": {"width": 10, "height": 6}, "path": [(0, 0), (9, 0)], "blocked": []},
            "waves": {"start_gold": 150, "start_hp": 20},
            "enemies": [ENEMY], "towers": [TOWER],
        })
        obstacle = world.focus.add_obstacle((2, 2), 25, (2, 1))
        self.assertTrue(world.focus.toggle("obstacle", obstacle.id))
        state = snapshot(world)
        self.assertEqual(state["focus"], {"kind": "obstacle", "id": obstacle.id})
        self.assertEqual(state["obstacles"], [{
            "id": obstacle.id, "cell": [2, 2], "size": [2, 1], "kind": "rock",
            "hp": 25.0, "max_hp": 25.0, "gold": 0,
        }])

    def test_stdio_toggle_focus_flow(self):
        payload = "\n".join([
            '{"type":"HELLO"}',
            '{"type":"start","level_id":1}',
            '{"type":"toggle_focus","target_kind":"enemy","target_id":999}',
            '{"type":"exit"}',
            "",
        ])
        result = subprocess.run(
            [sys.executable, "-B", "-m", "engine.main", "--stdio"],
            cwd=str(ROOT), input=payload, capture_output=True, text=True,
            encoding="utf-8", timeout=60,
        )
        self.assertEqual(result.returncode, 0, result.stderr)
        messages = [json.loads(line) for line in result.stdout.splitlines() if line.strip()]
        self.assertEqual(messages[0]["type"], "HELLO_ACK")
        self.assertEqual(messages[-1]["type"], "BYE")
        states = [m for m in messages if m["type"] == "state"]
        self.assertTrue(states)
        self.assertIn("focus", states[0])
        self.assertIn("obstacles", states[0])
        self.assertTrue(any(m["type"] == "info" and m["code"] == "bad_command" for m in messages))


if __name__ == "__main__":
    unittest.main()
