"""塔（L1 负责）。索敌规则见 CONTRACT D6：射程内、路径最靠前的敌人。"""

from __future__ import annotations

import math


class Tower:
    id: int
    type: str
    cell: tuple[int, int]
    level: int
    cooldown: float

    def __init__(self, entity_id: int, cfg: dict, cell, path=None) -> None:
        self.id = int(entity_id)
        self.type = str(cfg["type"])
        self.cell = (int(cell[0]), int(cell[1]))
        self.cfg = cfg
        self.levels: list[dict] = cfg["levels"]
        self.effect: dict = dict(cfg.get("effect") or {"kind": "single"})
        self.projectile_speed = float(cfg.get("projectile_speed", 0.0))
        self.cost = int(cfg.get("cost", 0))
        # 备用坐标源：敌人自带 path 时优先用敌人的（D2），否则退回塔的
        self.path = path

        self.level = 1
        self.cooldown = 0.0  # §10.1：建成即可开火
        self.invested = self.cost  # K3：建造价 + 已花升级价

    @property
    def stats(self) -> dict:
        return self.levels[self.level - 1]

    @property
    def damage(self) -> float:
        return float(self.stats["damage"])

    @property
    def range(self) -> float:
        return float(self.stats["range"])

    @property
    def interval(self) -> float:
        return float(self.stats["interval"])

    @property
    def upgrade_cost(self) -> int:
        return int(self.stats["upgrade_cost"])

    @property
    def pos(self) -> tuple[float, float]:
        return (self.cell[0] + 0.5, self.cell[1] + 0.5)

    def target(self, enemies):
        """D6：射程内（dist <= range）、路径最靠前（s 最大）的存活敌人；无则 None。"""
        best = None
        best_s = float("-inf")
        tx, ty = self.pos
        for enemy in enemies:
            if not getattr(enemy, "alive", True):
                continue
            path = getattr(enemy, "path", None) or self.path
            if path is None:
                raise ValueError(f"塔 {self.id} 缺少路径引用，无法换算敌人坐标（D2）")
            s = float(enemy.s)
            if s >= path.length:  # 已抵达终点，不算可攻击目标
                continue
            ex, ey = path.pos_at(s)
            if math.hypot(ex - tx, ey - ty) <= self.range and s > best_s:
                best, best_s = enemy, s
        return best

    def upgrade(self) -> bool:
        """升一级；已满级返回 False。升级不重置冷却（§10.1）。"""
        if self.level >= len(self.levels):
            return False
        self.level += 1
        return True
