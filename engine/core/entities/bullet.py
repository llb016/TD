"""子弹（L1 负责）。CONTRACT D6 规定默认追踪必中，不做弹道碰撞。"""

from __future__ import annotations

import math


class Bullet:
    id: int
    x: float
    y: float
    target_id: int
    speed: float
    damage: float
    alive: bool

    def __init__(
        self,
        entity_id: int,
        x: float,
        y: float,
        target_id: int,
        speed: float,
        damage: float,
        slow=None,
        path=None,
        splash=None,
    ) -> None:
        self.id = int(entity_id)
        self.x = float(x)
        self.y = float(y)
        self.target_id = int(target_id)
        self.speed = float(speed)
        self.damage = float(damage)
        self.slow = tuple(slow) if slow else None  # (factor, duration)，命中后由 combat 施加
        self.splash = tuple(splash) if splash else None  # (radius, factor)，命中点周围溅射
        self.path = path  # 备用坐标源，敌人自带 path 时优先用敌人的（D2）
        self.alive = True

    def move(self, dt: float, target) -> bool:
        """朝目标推进；返回 True 表示已命中。

        D6 追踪必中：不做弹道碰撞，只要目标还在就能追上。
        `target` 为 None（或已死亡）→ 子弹作废。
        """
        if not self.alive:
            return False
        if target is None or not getattr(target, "alive", True):
            self.alive = False
            return False

        path = getattr(target, "path", None) or self.path
        if path is None:
            raise ValueError(f"子弹 {self.id} 缺少路径引用，无法换算目标坐标（D2）")
        tx, ty = path.pos_at(target.s)

        dx, dy = tx - self.x, ty - self.y
        dist = math.hypot(dx, dy)
        travel = self.speed * float(dt)
        if dist <= travel:
            self.x, self.y = tx, ty
            self.alive = False
            return True

        ratio = travel / dist
        self.x += dx * ratio
        self.y += dy * ratio
        return False
