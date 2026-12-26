"""点击集火逻辑（L1 战斗线，见 CONTRACT §3 / D6）。

每局使用一个 FocusFire，沿用引擎的格心坐标和实体 ID。
未锁定目标时完全沿用 Tower.target 的自动索敌；锁定后射程内的塔优先集火，
够不到锁定目标的塔继续自动索敌，已发射子弹继续追踪开火时的目标。
"""

from __future__ import annotations

from dataclasses import dataclass, field
from math import hypot, isfinite
from typing import Literal

from ..protocol import events


@dataclass(frozen=True)
class TargetRef:
    kind: Literal["enemy", "obstacle"]
    id: int


@dataclass(frozen=True)
class _ObstaclePath:
    """为现有 Bullet.move() 提供不随行驶距离变化的坐标。"""

    center: tuple[float, float]

    def pos_at(self, _distance: float) -> tuple[float, float]:
        return self.center


@dataclass
class Obstacle:
    id: int
    cell: tuple[int, int]
    size: tuple[int, int]
    max_hp: float
    kind: str = "rock"
    reward: int = 0
    hp: float = field(init=False)
    path: _ObstaclePath = field(init=False, repr=False)
    s = 0.0

    def __post_init__(self) -> None:
        self.hp = self.max_hp
        self.path = _ObstaclePath(self.pos)

    @property
    def pos(self) -> tuple[float, float]:
        x, y = self.cell
        width, height = self.size
        return (x + width / 2, y + height / 2)

    @property
    def alive(self) -> bool:
        return self.hp > 0

    def cells(self):
        left, top = self.cell
        width, height = self.size
        for y in range(top, top + height):
            for x in range(left, left + width):
                yield (x, y)

    def take_damage(self, amount: float) -> None:
        self.hp = max(0.0, self.hp - max(0.0, float(amount)))

    def apply_slow(self, _factor: float, _duration: float, _now: float) -> None:
        """静止障碍物可以承受减速塔伤害，但没有移速状态。"""


class FocusFire:
    def __init__(self, world) -> None:
        self.world = world
        self.obstacles: dict[int, Obstacle] = {}
        self._locked: TargetRef | None = None

    @property
    def locked(self) -> TargetRef | None:
        """供状态快照读取。目标死亡、漏怪或被移除时自动清掉锁定。"""
        self._locked_target()
        return self._locked

    def toggle(self, kind: Literal["enemy", "obstacle"], entity_id: int) -> bool:
        """返回是否接受点击。无效或过期 ID 不会覆盖现有有效锁定。"""
        if kind not in ("enemy", "obstacle") or type(entity_id) is not int or entity_id < 1:
            return False
        clicked = TargetRef(kind, entity_id)
        if self._find(clicked) is None:
            return False
        self._locked = None if self._locked == clicked else clicked
        return True

    def add_obstacle(self, cell: tuple[int, int], hp: float,
                     size: tuple[int, int] = (1, 1), *,
                     kind: str = "rock", reward: int = 0) -> Obstacle:
        """原子占用一块可建区域；位置和血量不合法时不分配 ID 或格子。"""
        x, y = cell
        width, height = size
        hp = float(hp)
        if (any(type(value) is not int for value in (x, y, width, height))
                or width <= 0 or height <= 0 or not isfinite(hp) or hp <= 0):
            raise ValueError("障碍需要整数坐标、正整数尺寸和有限正血量")
        grid = self.world.grid
        if not grid.in_bounds((x, y)) or not grid.in_bounds((x + width - 1, y + height - 1)):
            raise ValueError("障碍超出地图")
        cells = [(column, row) for row in range(y, y + height) for column in range(x, x + width)]
        if not all(grid.is_buildable(point) for point in cells):
            raise ValueError("障碍不能覆盖已有的道路、固定禁建格或实体")

        obstacle = Obstacle(self.world.next_id(), (x, y), (width, height), hp,
                            kind=str(kind), reward=max(0, int(reward)))
        for point in cells:
            grid.occupy(point, obstacle.id)
        self.obstacles[obstacle.id] = obstacle
        return obstacle

    def target_for(self, tower):
        """射程内优先集火。每座够不到锁定目标的塔照常自动索敌。"""
        target = self._locked_target()
        if target is not None:
            x, y = self._position(target)
            tx, ty = tower.pos
            if hypot(x - tx, y - ty) <= tower.range:
                return target
        return tower.target(self.world.enemies)

    def projectile_targets(self) -> dict[int, object]:
        """供战斗循环查找已发射子弹的原始目标。切换锁定不会改变弹道。"""
        # 战斗结算仍按原逻辑检查敌人是否存活，障碍物追加到同一 ID 表。
        targets = {enemy.id: enemy for enemy in self.world.enemies}
        targets.update((obstacle.id, obstacle) for obstacle in self.obstacles.values() if obstacle.alive)
        return targets

    def cleanup(self) -> None:
        """在每帧伤害结算后释放被击毁障碍原有的格子，并结算击毁奖励（§3.2）。"""
        grid = self.world.grid
        for obstacle in list(self.obstacles.values()):
            if obstacle.alive:
                continue
            for point in obstacle.cells():
                if grid.occupant(point) == obstacle.id:
                    grid.release(point)
            del self.obstacles[obstacle.id]
            if obstacle.reward > 0:
                self.world.gold += obstacle.reward
                self.world.emit(events.gold(self.world.tick, obstacle.reward, self.world.gold))
            x, y = obstacle.pos
            self.world.emit(events.obstacle_destroyed(
                self.world.tick, obstacle.id, obstacle.kind, obstacle.reward, x, y))
        self._locked_target()

    def _locked_target(self):
        if self._locked is None:
            return None
        target = self._find(self._locked)
        if target is None:
            self._locked = None
        return target

    def _find(self, target: TargetRef):
        if target.kind == "obstacle":
            obstacle = self.obstacles.get(target.id)
            return obstacle if obstacle and obstacle.alive else None
        return next((enemy for enemy in self.world.enemies
                     if enemy.id == target.id and self._enemy_active(enemy)), None)

    def _enemy_active(self, enemy) -> bool:
        path = enemy.path or self.world.path
        return enemy.alive and enemy.s < path.length

    def _position(self, target) -> tuple[float, float]:
        return (target.path or self.world.path).pos_at(target.s)
