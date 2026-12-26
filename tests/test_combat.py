"""L1 · combat.resolve：索敌 → 开火 → 子弹推进 → 命中扣血（CONTRACT D4 / D6 / §3.3）。"""

from __future__ import annotations

import sys
import unittest
from pathlib import Path as _FsPath

ROOT = _FsPath(__file__).resolve().parents[1]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

from engine.core import combat  # noqa: E402
from engine.core.entities.bullet import Bullet  # noqa: E402
from engine.core.entities.enemy import Enemy  # noqa: E402
from engine.core.entities.tower import Tower  # noqa: E402
from engine.core.grid import Grid  # noqa: E402
from engine.core.path import Path  # noqa: E402

DT = 1.0 / 30.0
TICKS_PER_SHOT = 24  # interval 0.8s @ 30Hz

ARROW = {
    "type": "arrow",
    "cost": 60,
    "projectile_speed": 0,  # 瞬中，便于数枪
    "effect": {"kind": "single"},
    "levels": [{"damage": 8.0, "range": 2.5, "interval": 0.8, "upgrade_cost": 50}],
}
ARROW_SLOWED_PROJECTILE = dict(ARROW, projectile_speed=12.0)
# 与 engine/config/tower.json 一致的 3 级梯子，供 Step 6 的建/升/卖用例
ARROW_L3 = {
    "type": "arrow",
    "cost": 60,
    "projectile_speed": 12.0,
    "effect": {"kind": "single"},
    "levels": [
        {"damage": 8.0, "range": 2.5, "interval": 0.8, "upgrade_cost": 50},
        {"damage": 14.0, "range": 3.0, "interval": 0.7, "upgrade_cost": 80},
        {"damage": 22.0, "range": 3.5, "interval": 0.6, "upgrade_cost": 0},
    ],
}
SLOW_TOWER = dict(
    ARROW,
    type="slow",
    effect={"kind": "slow", "factor": 0.6, "duration": 1.5},
    levels=[{"damage": 3.0, "range": 2.5, "interval": 1.2, "upgrade_cost": 60}],
)


class FakeWorld:
    def __init__(self, path) -> None:
        self.path = path
        self.towers = {}
        self.enemies = []
        self.bullets = []
        self.events = []
        self.tick = 0
        self.gold = 150
        self.hp = 20
        self.kills = 0
        self.leaks = 0
        self._next_id = 1
        self.cfg = {"towers": [ARROW, SLOW_TOWER]}
        self.grid = Grid(16, 10, path_cells=[[0, 4], [10, 4]], blocked=[[2, 8]])

    def next_id(self) -> int:
        value = self._next_id
        self._next_id += 1
        return value

    def emit(self, event) -> None:
        self.events.append(event)


def make_world():
    return FakeWorld(Path([[0, 4], [10, 4]]))


def add_tower(world, cfg, cell=(0, 4)):
    tower = Tower(world.next_id(), cfg, cell, path=world.path)
    world.towers[tower.id] = tower
    return tower


def add_enemy(world, s=1.0, hp=40.0):
    enemy = Enemy(
        world.next_id(),
        {"type": "grunt", "hp": hp, "speed": 1.2, "leak_damage": 1, "gold_reward": 8, "armor": 0},
        path=world.path,
    )
    enemy.s = s
    world.enemies.append(enemy)
    return enemy


def run_ticks(world, ticks):
    for _ in range(ticks):
        world.tick += 1
        combat.resolve(world, DT)


class TestFiring(unittest.TestCase):
    def test_tower_fires_on_first_tick(self) -> None:
        world = make_world()
        add_tower(world, ARROW)
        enemy = add_enemy(world)
        run_ticks(world, 1)
        self.assertEqual(enemy.hp, 32.0)

    def test_shot_interval_is_0_8_seconds(self) -> None:
        world = make_world()
        add_tower(world, ARROW)
        enemy = add_enemy(world, hp=1000.0)
        shot_ticks = []
        last_hp = enemy.hp
        for _ in range(120):
            world.tick += 1
            combat.resolve(world, DT)
            if enemy.hp != last_hp:
                shot_ticks.append(world.tick)
                last_hp = enemy.hp
        self.assertEqual(
            shot_ticks,
            [1 + i * TICKS_PER_SHOT for i in range(5)],
        )

    def test_out_of_range_tower_never_fires(self) -> None:
        world = make_world()
        tower = add_tower(world, ARROW)
        enemy = add_enemy(world, s=9.0)  # (9.5,4.5) 距塔中心 9.0 > 2.5
        run_ticks(world, 60)
        self.assertEqual(enemy.hp, 40.0)
        self.assertEqual(world.bullets, [])
        self.assertLessEqual(tower.cooldown, 0.0)

    def test_no_enemies_means_no_shot(self) -> None:
        world = make_world()
        add_tower(world, ARROW)
        run_ticks(world, 40)
        self.assertEqual(world.bullets, [])

    def test_dead_enemy_is_not_targeted(self) -> None:
        world = make_world()
        add_tower(world, ARROW)
        enemy = add_enemy(world)
        enemy.alive = False
        run_ticks(world, 10)
        self.assertEqual(enemy.hp, 40.0)

    def test_kill_only_sets_alive_and_does_not_book_gold(self) -> None:
        world = make_world()
        add_tower(world, ARROW)
        enemy = add_enemy(world, hp=8.0)
        run_ticks(world, 5)
        self.assertIs(enemy.alive, False)
        self.assertEqual(enemy.hp, 0.0)
        self.assertEqual((world.kills, world.gold, world.hp), (0, 150, 20))
        self.assertEqual(world.events, [])

    def test_resolve_returns_empty_event_list(self) -> None:
        world = make_world()
        add_tower(world, ARROW)
        add_enemy(world)
        self.assertEqual(combat.resolve(world, DT), [])


class TestProjectiles(unittest.TestCase):
    def test_instant_tower_creates_no_bullet(self) -> None:
        world = make_world()
        add_tower(world, ARROW)
        add_enemy(world)
        run_ticks(world, 10)
        self.assertEqual(world.bullets, [])

    def test_projectile_tower_creates_bullet_that_hits(self) -> None:
        world = make_world()
        add_tower(world, ARROW_SLOWED_PROJECTILE)  # speed 12 → 0.4 格/帧
        enemy = add_enemy(world, s=1.0)  # 距塔 1.0 格
        world.tick += 1
        combat.resolve(world, DT)
        self.assertEqual(len(world.bullets), 1)
        bullet = world.bullets[0]
        self.assertEqual((bullet.target_id, bullet.damage), (enemy.id, 8.0))
        self.assertAlmostEqual(bullet.x, 0.9, places=6)  # 从 (0.5,4.5) 前进 0.4

        run_ticks(world, 2)  # 累计 1.2 格 > 1.0 → 命中
        self.assertIs(bullet.alive, False)
        self.assertEqual(enemy.hp, 32.0)

    def test_bullet_without_target_is_discarded(self) -> None:
        world = make_world()
        bullet = Bullet(world.next_id(), 0.5, 4.5, 999, 12.0, 8.0, path=world.path)
        world.bullets.append(bullet)
        world.tick += 1
        combat.resolve(world, DT)
        self.assertIs(bullet.alive, False)

    def test_second_bullet_on_dead_target_deals_no_extra_damage(self) -> None:
        world = make_world()
        enemy = add_enemy(world, s=1.0, hp=5.0)
        first = Bullet(world.next_id(), 1.5, 4.5, enemy.id, 12.0, 10.0, path=world.path)
        second = Bullet(world.next_id(), 1.5, 4.5, enemy.id, 12.0, 10.0, path=world.path)
        world.bullets.extend([first, second])
        world.tick += 1
        combat.resolve(world, DT)
        self.assertIs(enemy.alive, False)
        self.assertEqual(enemy.hp, 0.0)  # 只扣一次，没有被第二发打成 -5
        self.assertIs(first.alive, False)
        self.assertIs(second.alive, False)


class TestSlow(unittest.TestCase):
    def test_instant_slow_tower_slows_target(self) -> None:
        world = make_world()
        add_tower(world, SLOW_TOWER)
        enemy = add_enemy(world)
        run_ticks(world, 2)
        self.assertAlmostEqual(enemy.slow_factor_now, 0.6, places=6)
        self.assertAlmostEqual(enemy.slow_remaining, 1.5, places=6)

    def test_projectile_slow_tower_slows_on_hit(self) -> None:
        world = make_world()
        cfg = dict(SLOW_TOWER, projectile_speed=12.0)
        add_tower(world, cfg)
        enemy = add_enemy(world, s=1.0)
        run_ticks(world, 4)
        self.assertLess(enemy.slow_factor_now, 1.0)

    def test_single_tower_has_no_slow_effect(self) -> None:
        world = make_world()
        add_tower(world, ARROW)
        enemy = add_enemy(world)
        run_ticks(world, 3)
        self.assertEqual(enemy.slow_factor_now, 1.0)


class TestPlaceTower(unittest.TestCase):
    def setUp(self) -> None:
        self.world = make_world()
        self.world.cfg = {"towers": [ARROW_L3, SLOW_TOWER]}

    def test_place_success(self) -> None:
        ok, reason = combat.place_tower(self.world, "arrow", (1, 3))
        self.assertEqual((ok, reason), (True, ""))
        self.assertEqual(len(self.world.towers), 1)
        tower = next(iter(self.world.towers.values()))
        self.assertEqual((tower.type, tower.cell, tower.level), ("arrow", (1, 3), 1))
        self.assertEqual(self.world.grid.occupant((1, 3)), tower.id)
        self.assertFalse(self.world.grid.is_buildable((1, 3)))

    def test_place_accepts_list_cell(self) -> None:
        ok, _ = combat.place_tower(self.world, "arrow", [1, 3])
        self.assertTrue(ok)
        self.assertIsNotNone(self.world.grid.occupant((1, 3)))

    def test_does_not_touch_gold(self) -> None:
        combat.place_tower(self.world, "arrow", (1, 3))
        self.assertEqual(self.world.gold, 150)  # D7：入账归 L2

    def test_unknown_type_is_bad_command(self) -> None:
        self.assertEqual(combat.place_tower(self.world, "laser", (1, 3)), (False, "bad_command"))

    def test_malformed_cell_is_bad_command(self) -> None:
        self.assertEqual(combat.place_tower(self.world, "arrow", "nope"), (False, "bad_command"))
        self.assertEqual(combat.place_tower(self.world, "arrow", (1,)), (False, "bad_command"))

    def test_out_of_bounds_is_blocked(self) -> None:
        self.assertEqual(combat.place_tower(self.world, "arrow", (16, 0)), (False, "blocked"))
        self.assertEqual(combat.place_tower(self.world, "arrow", (-1, 0)), (False, "blocked"))

    def test_on_path_is_blocked(self) -> None:
        self.assertEqual(combat.place_tower(self.world, "arrow", (3, 4)), (False, "blocked"))
        self.assertEqual(self.world.towers, {})

    def test_on_blocked_cell_is_blocked(self) -> None:
        self.assertEqual(combat.place_tower(self.world, "arrow", (2, 8)), (False, "blocked"))

    def test_second_tower_on_same_cell_is_occupied(self) -> None:
        self.assertTrue(combat.place_tower(self.world, "arrow", (1, 3))[0])
        self.assertEqual(combat.place_tower(self.world, "slow", (1, 3)), (False, "occupied"))
        self.assertEqual(len(self.world.towers), 1)

    def test_not_enough_gold_is_too_poor(self) -> None:
        self.world.gold = 50
        self.assertEqual(combat.place_tower(self.world, "arrow", (1, 3)), (False, "too_poor"))
        self.assertEqual(self.world.towers, {})
        self.assertTrue(self.world.grid.is_buildable((1, 3)))

    def test_exact_gold_is_enough(self) -> None:
        self.world.gold = 60
        self.assertEqual(combat.place_tower(self.world, "arrow", (1, 3)), (True, ""))


class TestUpgradeTower(unittest.TestCase):
    def setUp(self) -> None:
        self.world = make_world()
        self.world.cfg = {"towers": [ARROW_L3, SLOW_TOWER]}
        combat.place_tower(self.world, "arrow", (1, 3))
        self.tower = next(iter(self.world.towers.values()))

    def test_upgrade_success_returns_cost(self) -> None:
        self.assertEqual(combat.upgrade_tower(self.world, self.tower.id), (True, "", 50))
        self.assertEqual(self.tower.level, 2)
        self.assertEqual(self.tower.invested, 110)
        self.assertEqual(self.world.gold, 150)  # 不扣钱

    def test_unknown_tower_is_no_tower(self) -> None:
        self.assertEqual(combat.upgrade_tower(self.world, 999), (False, "no_tower", 0))

    def test_too_poor(self) -> None:
        self.world.gold = 49
        self.assertEqual(combat.upgrade_tower(self.world, self.tower.id), (False, "too_poor", 0))
        self.assertEqual(self.tower.level, 1)
        self.assertEqual(self.tower.invested, 60)

    def test_max_level(self) -> None:
        combat.upgrade_tower(self.world, self.tower.id)
        combat.upgrade_tower(self.world, self.tower.id)
        self.assertEqual(self.tower.level, 3)
        self.assertEqual(combat.upgrade_tower(self.world, self.tower.id), (False, "max_level", 0))
        self.assertEqual(self.tower.level, 3)

    def test_upgrade_keeps_cooldown(self) -> None:
        self.tower.cooldown = 0.5
        combat.upgrade_tower(self.world, self.tower.id)
        self.assertEqual(self.tower.cooldown, 0.5)


class TestSellTower(unittest.TestCase):
    def setUp(self) -> None:
        self.world = make_world()
        self.world.cfg = {"towers": [ARROW_L3, SLOW_TOWER]}
        combat.place_tower(self.world, "arrow", (1, 3))
        self.tower = next(iter(self.world.towers.values()))

    def test_unknown_tower_is_no_tower(self) -> None:
        self.assertEqual(combat.sell_tower(self.world, 999), (False, "no_tower", 0))

    def test_refund_is_60_percent_of_invested(self) -> None:
        combat.upgrade_tower(self.world, self.tower.id)  # invested 60 + 50 = 110
        self.assertEqual(combat.sell_tower(self.world, self.tower.id), (True, "", 66))

    def test_refund_rounds_down(self) -> None:
        # 61 * 0.6 = 36.6 → 36
        tower = self.tower
        tower.invested = 61
        self.assertEqual(combat.sell_tower(self.world, tower.id), (True, "", 36))

    def test_sell_removes_tower_and_frees_cell(self) -> None:
        ok, _, refund = combat.sell_tower(self.world, self.tower.id)
        self.assertTrue(ok)
        self.assertEqual(refund, 36)
        self.assertEqual(self.world.towers, {})
        self.assertIsNone(self.world.grid.occupant((1, 3)))
        self.assertTrue(self.world.grid.is_buildable((1, 3)))

    def test_sell_does_not_touch_gold(self) -> None:
        combat.sell_tower(self.world, self.tower.id)
        self.assertEqual(self.world.gold, 150)

    def test_cell_can_be_rebuilt_after_sell(self) -> None:
        combat.sell_tower(self.world, self.tower.id)
        self.assertEqual(combat.place_tower(self.world, "slow", (1, 3)), (True, ""))


def ledger(world):
    """L1 必须完全不改的账目字段（D7 / §3.3：金币、血量、击杀、漏怪、事件归 loop/main）。"""
    return (world.gold, world.hp, world.kills, world.leaks, len(world.events))


class TestL1DoesNotTouchLedger(unittest.TestCase):
    """回归守卫：L1 只判定 + 返回金额，任何入口都不得改动账目。"""

    def setUp(self) -> None:
        self.world = make_world()
        self.world.cfg = {"towers": [ARROW_L3, SLOW_TOWER]}

    def test_place_upgrade_sell_leave_ledger_untouched(self) -> None:
        before = ledger(self.world)
        self.assertTrue(combat.place_tower(self.world, "arrow", (1, 3))[0])
        self.assertEqual(ledger(self.world), before)

        tower_id = next(iter(self.world.towers))
        self.assertTrue(combat.upgrade_tower(self.world, tower_id)[0])
        self.assertEqual(ledger(self.world), before)

        self.assertTrue(combat.sell_tower(self.world, tower_id)[0])
        self.assertEqual(ledger(self.world), before)

    def test_failed_commands_leave_ledger_untouched(self) -> None:
        before = ledger(self.world)
        combat.place_tower(self.world, "arrow", (3, 4))  # blocked
        combat.place_tower(self.world, "nope", (1, 3))  # bad_command
        combat.upgrade_tower(self.world, 999)  # no_tower
        combat.sell_tower(self.world, 999)  # no_tower
        self.assertEqual(ledger(self.world), before)

    def test_resolve_kill_leaves_ledger_untouched(self) -> None:
        combat.place_tower(self.world, "arrow", (1, 3))
        enemy = add_enemy(self.world, hp=8.0)
        before = ledger(self.world)
        run_ticks(self.world, 10)
        self.assertIs(enemy.alive, False)  # 确认真的打死了
        self.assertEqual(ledger(self.world), before)

    def test_slow_tower_hit_leaves_ledger_untouched(self) -> None:
        combat.place_tower(self.world, "slow", (1, 3))
        enemy = add_enemy(self.world, hp=1000.0)
        before = ledger(self.world)
        run_ticks(self.world, 30)
        self.assertLess(enemy.slow_factor_now, 1.0)  # 确认真的减速了
        self.assertEqual(ledger(self.world), before)


class TestTargetingOrder(unittest.TestCase):
    """K8（待冻结）：同一帧多塔按 id 升序开火，行为稳定可预测。"""

    def test_towers_fire_in_ascending_id_order(self) -> None:
        world = make_world()
        # 两座塔伤害不同，靠子弹载荷区分顺序（同目标时 target_id 无法区分）
        arrow = dict(ARROW_L3, projectile_speed=12.0, levels=[{"damage": 8.0, "range": 2.5, "interval": 0.8, "upgrade_cost": 0}])
        slow = dict(SLOW_TOWER, projectile_speed=12.0, levels=[{"damage": 3.0, "range": 2.5, "interval": 1.2, "upgrade_cost": 0}])
        tower_a = add_tower(world, arrow, (0, 4))
        tower_b = add_tower(world, slow, (1, 4))
        self.assertLess(tower_a.id, tower_b.id)
        # 故意让 id 大的塔排在字典前面，验证 resolve 自己按 id 排序
        world.towers = {tower_b.id: tower_b, tower_a.id: tower_a}
        add_enemy(world, s=2.0)

        world.tick += 1
        combat.resolve(world, DT)

        self.assertEqual([b.damage for b in world.bullets], [8.0, 3.0])

    def test_both_towers_apply_damage_when_instant(self) -> None:
        world = make_world()
        add_tower(world, ARROW, (0, 4))
        add_tower(world, ARROW, (1, 4))
        enemy = add_enemy(world, hp=100.0)
        run_ticks(world, 1)
        self.assertEqual(enemy.hp, 84.0)  # 两座塔各 8 点，同帧都生效


class TestBulletOnTargetKilledSameFrame(unittest.TestCase):
    """K7（待冻结）：目标在同一帧被别的塔打死 → 飞行中的子弹作废，不叠加伤害。"""

    def test_in_flight_bullet_is_discarded_after_target_dies(self) -> None:
        world = make_world()
        killer = add_tower(world, ARROW, (0, 4))  # 瞬中，先结算
        shooter = add_tower(world, ARROW_SLOWED_PROJECTILE, (0, 4))
        enemy = add_enemy(world, s=1.0, hp=8.0)
        # 上一帧 shooter 已开火，子弹还在飞
        in_flight = Bullet(world.next_id(), 0.5, 4.5, enemy.id, 12.0, 8.0, path=world.path)
        world.bullets.append(in_flight)

        world.tick += 1
        combat.resolve(world, DT)

        self.assertIs(enemy.alive, False)
        self.assertEqual(enemy.hp, 0.0)  # 只被 killer 扣了一次，没被打成 -8
        self.assertIs(in_flight.alive, False)
        self.assertGreater(killer.id, 0)
        self.assertGreater(shooter.id, 0)


BOMB_INSTANT = {
    "type": "bomb",
    "cost": 90,
    "projectile_speed": 0,
    "effect": {"kind": "splash", "radius": 1.25, "factor": 0.5},
    "levels": [{"damage": 20.0, "range": 2.5, "interval": 1.0, "upgrade_cost": 0}],
}
BOMB_FLYING = dict(BOMB_INSTANT, projectile_speed=9.0)


class TestSplash(unittest.TestCase):
    """BOMB · 溅射：主目标全额，命中点 radius 内其它存活敌人按 factor 受伤。"""

    def setUp(self) -> None:
        self.world = make_world()
        add_tower(self.world, BOMB_INSTANT, (0, 4))  # 塔心 (0.5, 4.5)
        self.primary = add_enemy(self.world, s=2.0)  # (2.5, 4.5) 射程 2.0 内最靠前
        self.near = add_enemy(self.world, s=1.0)  # 距命中点 1.0
        self.far = add_enemy(self.world, s=4.0)  # 距命中点 2.0 > 1.25

    def test_primary_full_and_neighbours_fraction(self) -> None:
        run_ticks(self.world, 1)
        self.assertEqual(self.primary.hp, 20.0)
        self.assertEqual(self.near.hp, 30.0)
        self.assertEqual(self.far.hp, 40.0)

    def test_radius_boundary_is_inclusive(self) -> None:
        edge = add_enemy(self.world, s=0.75)  # (1.25, 4.5)，距命中点正好 1.25
        run_ticks(self.world, 1)
        self.assertEqual(edge.hp, 30.0)

    def test_splash_respects_armor(self) -> None:
        self.near.armor = 2.0
        run_ticks(self.world, 1)
        self.assertEqual(self.near.hp, 32.0)  # 20*0.5 - 2

    def test_dead_neighbour_is_not_hit(self) -> None:
        self.near.alive = False
        run_ticks(self.world, 1)
        self.assertEqual(self.near.hp, 40.0)

    def test_splash_does_not_double_hit_primary(self) -> None:
        run_ticks(self.world, 1)
        self.assertEqual(self.primary.hp, 20.0)  # 不是 20 - 10

    def test_flying_bullet_carries_splash_and_splashes_on_hit(self) -> None:
        world = make_world()
        add_tower(world, BOMB_FLYING, (0, 4))
        target = add_enemy(world, s=1.0)  # (1.5, 4.5)，距塔 1.0
        side = add_enemy(world, s=0.4)  # (0.9, 4.5)，距命中点 0.6
        world.tick += 1
        combat.resolve(world, DT)
        self.assertEqual(len(world.bullets), 1)
        bullet = world.bullets[0]
        self.assertEqual(bullet.splash, (1.25, 0.5))
        run_ticks(world, 3)  # 9 格/秒 → 0.3 格/帧，4 帧共 1.2 > 1.0
        self.assertIs(bullet.alive, False)
        self.assertEqual(target.hp, 20.0)
        self.assertEqual(side.hp, 30.0)


if __name__ == "__main__":
    unittest.main()
