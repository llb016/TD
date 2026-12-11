"""固定步长主循环（L2 驱动线负责，见 CONTRACT D3 / D4 / D8 / I5）。

D4 的顺序是契约的一部分，实现时不要调换：
① 指令入队（由 main 在 tick 之前处理）
② 敌人移动
③ 塔索敌开火
④ 子弹推进与命中
⑤ 死亡/漏怪清理
⑥ 波次推进
⑦ 发事件（调用方负责）
⑧ 输出快照（调用方负责）
"""

from __future__ import annotations

from ..protocol import events
from . import waves
from .combat import resolve
from .world import Phase

DT = 1.0 / 30.0


def tick(world) -> None:
    if world.paused or world.phase is not Phase.RUNNING:
        return

    world.tick += 1
    leaked = _move_enemies(world)
    if world.hp > 0:
        world.events.extend(resolve(world, DT))
    _cleanup(world, leaked)
    if world.hp > 0:
        waves.advance(world, DT)
    over, result = is_over(world)
    if over:
        world.phase = Phase.OVER
        world.result = result


def _move_enemies(world) -> set[int]:
    leaked = set()
    for enemy in world.enemies:
        if not enemy.alive:
            continue
        if enemy.step(DT, enemy.path or world.path):
            continue
        world.leaks += 1
        leaked.add(enemy.id)
        enemy.alive = False
        world.hp = max(0, world.hp - enemy.leak_damage)
        world.emit(
            events.leak(world.tick, enemy.id, enemy.type, enemy.leak_damage, world.hp)
        )
        if world.hp == 0:
            break
    return leaked


def _cleanup(world, leaked) -> None:
    survivors = []
    for enemy in world.enemies:
        if enemy.id in leaked:
            continue
        if enemy.alive:
            survivors.append(enemy)
            continue
        world.kills += 1
        world.gold += enemy.gold_reward
        x, y = (enemy.path or world.path).pos_at(enemy.s)
        world.emit(events.kill(world.tick, enemy.id, enemy.type, enemy.gold_reward, x, y))
        world.emit(events.gold(world.tick, enemy.gold_reward, world.gold))
    world.enemies = survivors

    world.bullets = [bullet for bullet in world.bullets if bullet.alive]


def is_over(world) -> tuple[bool, str]:
    """(结束?, "WIN" | "LOSE" | "")。D8：血量为 0 立即判负；全部波次清空判胜。"""
    if world.phase is Phase.OVER:
        return True, world.result
    if world.hp <= 0:
        return True, "LOSE"
    total_waves = len(world.cfg["waves"]["waves"])
    if world.wave_index >= total_waves and not getattr(world, "wave_active", False) and not world.enemies:
        return True, "WIN"
    return False, ""
