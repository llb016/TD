"""敌人（L1 负责）。位置只存已行驶距离 s（CONTRACT D2）。"""

from __future__ import annotations


class Enemy:
    id: int
    type: str
    hp: float
    max_hp: float
    speed: float
    s: float
    alive: bool
    leak_damage: int
    gold_reward: int
    armor: float
    slow_factor: float
    slow_until: float
    slow_remaining: float

    def __init__(self, entity_id: int, cfg: dict, path=None) -> None:
        self.id = int(entity_id)
        self.type = str(cfg["type"])
        self.max_hp = float(cfg.get("max_hp", cfg["hp"]))
        self.hp = float(cfg["hp"])
        self.speed = float(cfg["speed"])
        self.leak_damage = int(cfg.get("leak_damage", 0))
        self.gold_reward = int(cfg.get("gold_reward", 0))
        self.armor = float(cfg.get("armor", 0.0))
        # D2：位置事实来源 = 路径引用 + s，不缓存 x/y
        self.path = path

        self.s = 0.0
        self.alive = True

        # 减速状态（K4）：同一敌人只保留一个效果
        self.slow_factor = 1.0
        self.slow_until = 0.0  # 调用方时钟（秒）下的到期时刻，仅供外部观察
        self.slow_remaining = 0.0  # 内部计时基准，由 step 按 dt 递减

    @property
    def pos(self) -> tuple[float, float]:
        """格心坐标，唯一出口是 path.pos_at(s)（D2 / K1）。"""
        if self.path is None:
            raise ValueError(f"敌人 {self.id} 没有路径引用，无法换算坐标（D2）")
        return self.path.pos_at(self.s)

    @property
    def slow_factor_now(self) -> float:
        """当前生效的速度倍率；减速已过期则为 1.0。"""
        return self.slow_factor if self.slow_remaining > 0.0 else 1.0

    def step(self, dt: float, path) -> bool:
        """前进 dt 秒；返回 True 表示仍在路上，False 表示已抵达终点（漏怪）。"""
        if not self.alive:
            return False

        if self.slow_remaining > 0.0:
            self.slow_remaining = max(0.0, self.slow_remaining - float(dt))
            if self.slow_remaining == 0.0:
                self.slow_factor = 1.0

        self.s += self.speed * self.slow_factor_now * float(dt)
        if self.s >= path.length:
            self.s = path.length
            # 漏怪≠死亡：alive 保持 True，扣血与事件由 loop._move_enemies 负责
            return False
        return True

    def apply_slow(self, factor: float, duration: float, now: float = 0.0) -> None:
        """施加减速（K4）：不叠加，factor 取小、duration 取大，禁止乘算。"""
        factor = float(factor)
        duration = float(duration)
        if factor >= 1.0 or duration <= 0.0:
            return
        if self.slow_remaining <= 0.0:
            self.slow_factor = 1.0
            self.slow_remaining = 0.0
        self.slow_factor = min(self.slow_factor, factor)
        self.slow_remaining = max(self.slow_remaining, duration)
        self.slow_until = float(now) + self.slow_remaining

    def take_damage(self, amount: float) -> None:
        """扣血（含护甲）；血量归零只置 alive=False，击杀入账由 loop._cleanup 负责。"""
        self.hp -= max(float(amount) - self.armor, 0.0)
        if self.hp <= 0.0:
            self.hp = 0.0
            self.alive = False
