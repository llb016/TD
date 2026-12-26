"""每帧状态快照（CONTRACT §3.1 / R7）。

坐标一律取格子中心，并保留 2 位小数以控制单帧体积。
"""

from __future__ import annotations


def _r(value: float) -> float:
    return round(float(value), 2)


def snapshot(world) -> dict:
    towers = [
        [tower.id, tower.type, int(tower.cell[0]), int(tower.cell[1]), int(tower.level)]
        for tower in world.towers.values()
    ]

    enemies = []
    for enemy in world.enemies:
        path = getattr(enemy, "path", None) or world.path
        x, y = path.pos_at(enemy.s)
        enemies.append([enemy.id, enemy.type, _r(x), _r(y), _r(enemy.hp), _r(enemy.max_hp)])

    bullets = [
        [bullet.id, _r(bullet.x), _r(bullet.y), bullet.target_id] for bullet in world.bullets
    ]

    waves_cfg = (getattr(world, "cfg", None) or {}).get("waves") or {}
    schedule = waves_cfg.get("waves") if isinstance(waves_cfg, dict) else None
    state = {
        "type": "state",
        "tick": int(world.tick),
        "gold": int(world.gold),
        "hp": int(world.hp),
        "wave": int(world.wave_index),
        "total_waves": len(schedule) if isinstance(schedule, list) else 0,
        "paused": bool(world.paused),
        "speed": int(world.speed),
        "towers": towers,
        "enemies": enemies,
        "bullets": bullets,
    }

    # 点击集火扩展字段：保留旧字段，旧界面可直接忽略这两个新键。
    focus = getattr(world, "focus", None)
    if focus is not None:
        locked = focus.locked
        state["focus"] = None if locked is None else {"kind": locked.kind, "id": locked.id}
        state["obstacles"] = [
            {
                "id": int(obstacle.id),
                "cell": [int(obstacle.cell[0]), int(obstacle.cell[1])],
                "size": [int(obstacle.size[0]), int(obstacle.size[1])],
                "kind": obstacle.kind,
                "hp": _r(obstacle.hp),
                "max_hp": _r(obstacle.max_hp),
                "gold": int(obstacle.reward),
            }
            for obstacle in focus.obstacles.values()
        ]
    return state
