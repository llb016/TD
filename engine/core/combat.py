"""战斗结算（L1 战斗线负责，见 CONTRACT §2 / D6 / D7）。

三件必须遵守的事：
1. 距离用格、时间用秒，射程判定 dist <= range。
2. resolve 只做伤害与 alive 标记：击杀/漏怪的**事件与金币、扣血由 loop 统一处理**
   （loop._move_enemies 发 leak，loop._cleanup 发 kill 并加金币），这里再发一次就是重复入账。
3. 只返回本次 tick 额外产生的事件（通常为空列表），不直接输出 JSON。
"""

from __future__ import annotations

import math

from .entities.bullet import Bullet
from .entities.tower import Tower

TICKS_PER_SECOND = 30.0  # D3：固定 DT = 1/30
_READY_EPS = 1e-9  # 逐帧累减的浮点余差，避免"每 0.8 秒一枪"漏帧


def _now(world) -> float:
    """调用方时钟（秒），只用于减速到期时刻（K4）。"""
    return float(getattr(world, "tick", 0)) / TICKS_PER_SECOND


def _slow_payload(effect):
    """塔的 effect → (factor, duration)；非减速塔返回 None。"""
    if not effect or effect.get("kind") != "slow":
        return None
    return (float(effect.get("factor", 1.0)), float(effect.get("duration", 0.0)))


def _splash_payload(effect):
    """塔的 effect → (radius, factor)；非溅射塔返回 None。"""
    if not effect or effect.get("kind") != "splash":
        return None
    return (float(effect.get("radius", 0.0)), float(effect.get("factor", 0.0)))


def _splash_damage(world, primary, x: float, y: float, splash, damage: float) -> None:
    """命中点半径内的其它存活敌人按 factor 受伤；主目标不重复结算。"""
    radius, factor = splash
    amount = float(damage) * float(factor)
    if amount <= 0.0:
        return
    for enemy in world.enemies:
        if enemy is primary or not getattr(enemy, "alive", True):
            continue
        ex, ey = enemy.pos
        if math.hypot(ex - x, ey - y) <= radius + 1e-9:
            enemy.take_damage(amount)


def resolve(world, dt: float) -> list:
    """③索敌开火 ④子弹推进命中。

    只改敌人血量与 alive；击杀/漏怪的事件与金币、扣血由 loop 负责（§3.3），这里不碰。
    """
    now = _now(world)
    dt = float(dt)
    focus = getattr(world, "focus", None)

    for tower in sorted(world.towers.values(), key=lambda item: item.id):
        tower.cooldown -= dt
        if tower.cooldown > _READY_EPS:
            continue
        tower.cooldown = 0.0  # 无目标时不对齐成负值，避免空转累积

        target = focus.target_for(tower) if focus is not None else tower.target(world.enemies)
        if target is None:
            continue
        tower.cooldown = tower.interval

        if tower.projectile_speed <= 0.0:  # 瞬中：不创建子弹
            target.take_damage(tower.damage)
            payload = _slow_payload(tower.effect)
            if payload is not None and target.alive:
                target.apply_slow(payload[0], payload[1], now)
            splash = _splash_payload(tower.effect)
            if splash is not None and hasattr(target, "pos"):
                target_x, target_y = target.pos
                _splash_damage(world, target, target_x, target_y, splash, tower.damage)
        else:
            world.bullets.append(
                Bullet(
                    world.next_id(),
                    tower.pos[0],
                    tower.pos[1],
                    target.id,
                    tower.projectile_speed,
                    tower.damage,
                    slow=_slow_payload(tower.effect),
                    path=world.path,
                    splash=_splash_payload(tower.effect),
                )
            )

    alive_by_id = focus.projectile_targets() if focus is not None else {
        enemy.id: enemy for enemy in world.enemies
    }
    for bullet in list(world.bullets):
        target = alive_by_id.get(bullet.target_id)
        if target is not None and not target.alive:
            target = None  # K7：目标已在本帧被击杀，子弹作废
        if not bullet.move(dt, target):
            continue
        target.take_damage(bullet.damage)
        if bullet.slow is not None and target.alive:
            target.apply_slow(bullet.slow[0], bullet.slow[1], now)
        if bullet.splash is not None:
            _splash_damage(world, target, bullet.x, bullet.y, bullet.splash, bullet.damage)

    if focus is not None:
        focus.cleanup()
    return []


def _cell_pair(cell):
    """格子坐标归一化成 (int, int)；形状不对返回 None。"""
    try:
        x, y = cell
        return (int(x), int(y))
    except (TypeError, ValueError):
        return None


def _tower_cfg(world, tower_type):
    for cfg in world.cfg["towers"]:
        if cfg["type"] == tower_type:
            return cfg
    return None


def place_tower(world, tower_type: str, cell) -> tuple[bool, str]:
    """合法性判定（界内/可建/未占用），返回 (ok, 原因)。金币由 L2 扣。"""
    cfg = _tower_cfg(world, tower_type)
    if cfg is None:
        return (False, "bad_command")

    point = _cell_pair(cell)
    if point is None:
        return (False, "bad_command")

    grid = world.grid
    if not grid.in_bounds(point):
        return (False, "blocked")
    if grid.occupant(point) is not None:
        return (False, "occupied")
    if not grid.is_buildable(point):
        return (False, "blocked")  # 路面 / 障碍物

    if world.gold < int(cfg["cost"]):
        return (False, "too_poor")

    tower = Tower(world.next_id(), cfg, point, path=world.path)
    world.towers[tower.id] = tower
    grid.occupy(point, tower.id)
    return (True, "")


def upgrade_tower(world, tower_id: int) -> tuple[bool, str, int]:
    """返回 (ok, 原因, 消耗金币)。"""
    tower = world.towers.get(tower_id)
    if tower is None:
        return (False, "no_tower", 0)
    if tower.level >= len(tower.levels):
        return (False, "max_level", 0)

    cost = tower.upgrade_cost  # 当前等级的升级价，先取再升
    if world.gold < cost:
        return (False, "too_poor", 0)

    tower.upgrade()
    tower.invested += cost
    return (True, "", cost)


def sell_tower(world, tower_id: int) -> tuple[bool, str, int]:
    """返回 (ok, 原因, 返还金币)。"""
    tower = world.towers.get(tower_id)
    if tower is None:
        return (False, "no_tower", 0)

    # K3：refund = floor(invested * 0.6)。用整数算（×3÷5）保持精确，不依赖浮点取整
    refund = int(tower.invested) * 3 // 5

    del world.towers[tower_id]
    world.grid.release(tower.cell)
    return (True, "", refund)
