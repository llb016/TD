"""世界状态容器（L2 驱动线负责，见 CONTRACT §2 / D5）。

World 是唯一持有状态的地方：L1 只读它的 grid/path/rng 并往 events 里 append。
"""

from __future__ import annotations

import random
from enum import Enum

from .focus_fire import FocusFire
from .grid import Grid
from .path import Path
from .portal_path import PortalPath


class Phase(str, Enum):
    IDLE = "idle"
    RUNNING = "running"
    OVER = "over"


class World:
    def __init__(self, level_id: int, cfg: dict, seed: int = 0) -> None:
        self.level_id = int(level_id)
        self.cfg = cfg
        self.rng = random.Random(seed)

        map_cfg = cfg["map"]
        routes = map_cfg.get("routes", ())
        self.routes = {route["id"]: PortalPath(route["legs"]) for route in routes}
        sections = (leg for route in routes for leg in route["legs"])
        self.grid = Grid(
            map_cfg["grid"]["width"],
            map_cfg["grid"]["height"],
            path_cells=() if routes else map_cfg["path"],
            blocked=map_cfg.get("blocked", ()),
            path_sections=sections,
        )
        self.path = self.routes[routes[0]["id"]] if routes else Path(map_cfg["path"])

        self.tick = 0
        self.gold = int(cfg["waves"]["start_gold"])
        self.hp = int(cfg["waves"]["start_hp"])
        self.wave_index = 0
        self.wave_active = False
        self.wave_requested = False
        self.wave_elapsed = 0.0
        self.intermission = 0.0
        self.first_wave_delay = float(cfg["waves"].get("first_wave_delay", 0.0))
        self.group_spawned: list[int] = []
        self.enemy_types = {enemy["type"]: enemy for enemy in cfg["enemies"]}
        self.result = ""
        self.speed = 1
        self.paused = False
        self.phase = Phase.RUNNING

        self.towers: dict[int, object] = {}
        self.enemies: list = []
        self.bullets: list = []
        self.events: list[dict] = []

        self.kills = 0
        self.leaks = 0
        self._next_id_value = 1
        self.focus = FocusFire(self)
        # 地图自带的可破坏障碍（§4.1 obstacles）：占住可建格，击毁后释放并给金币
        for spec in map_cfg.get("obstacles", ()):
            self.focus.add_obstacle(
                tuple(spec["cell"]), spec["hp"], tuple(spec["size"]),
                kind=spec["kind"], reward=spec["gold"],
            )

    @classmethod
    def create(cls, level_id: int, cfg: dict, seed: int = 0) -> "World":
        return cls(level_id, cfg, seed)

    def next_id(self) -> int:
        """全局唯一、单调递增、永不复用（D5）。"""
        value = self._next_id_value
        self._next_id_value += 1
        return value

    def emit(self, event: dict) -> None:
        self.events.append(event)
