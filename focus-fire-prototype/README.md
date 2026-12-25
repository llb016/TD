# 点击目标集火

`focus_fire.py` 是可独立合入逻辑组的 Python 模块，与本地 Qt 游戏分开。根据本地逻辑组版本的 `World`、`Grid`、`Tower`、`Enemy` 和 `Bullet` 接口实现。

未点击目标或取消锁定后，直接调用现有的 `Tower.target(world.enemies)`，优先攻击射程内沿路径最靠前的存活怪物，障碍物不参与自动索敌。点击怪物或障碍后，射程内的塔优先攻击该目标。再次点击同一个目标取消，点击另一个有效目标则切换。够不到目标的塔继续自动索敌，已发射的子弹继续追踪开火时的目标。目标死亡、离场或被击毁后自动解除锁定。

## 合入位置

1. 在每局 `World` 创建后初始化 `world.focus = FocusFire(world)`。可破坏障碍使用 `world.focus.add_obstacle((x, y), hp, size=(width, height))`；地图配置中的 `blocked` 留给永久禁建格。多格障碍任一点被点到，界面都发送同一个 ID。
2. 在命令解析和运行态分发中接入 `{"type":"toggle_focus","target_kind":"enemy","target_id":12}`。障碍使用 `"obstacle"`。校验种类与正整数 ID 后调用 `world.focus.toggle(kind, id)`，返回 `False` 表示点击已失效或不存在。接入时可用引擎已有的指令状态限制。
3. 在 `engine/core/combat.py` 的 `resolve` 中，将 `tower.target(world.enemies)` 换成 `world.focus.target_for(tower)`，将 `alive_by_id` 的来源换成 `world.focus.projectile_targets()`，并在子弹结算循环之后调用 `world.focus.cleanup()`。沿用原有冷却、追踪子弹、瞬中与击杀奖励逻辑。
4. 在状态快照里公布 `world.focus.locked` 的类型和 ID，以及 `world.focus.obstacles.values()` 中障碍的 ID、格子范围和剩余血量。界面用怪物已有的 ID 与障碍 ID 上报点击，依据快照显示锁定标记。接入时保留旧快照字段，新增字段供支持集火的界面读取。

## 本地测试

在逻辑组 GitHub 仓库根目录运行，测试使用仓库内的真实引擎类。

```sh
python -B -m unittest discover -s focus-fire-prototype -v
```

如果将模块单独解压到仓库外，先将逻辑组仓库根目录加入 `PYTHONPATH`。
