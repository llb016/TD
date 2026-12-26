# 协议规范 PROTOCOL v1

> 搭桥组产出，对应 [docs/TEAM_INTERFACE.md](./docs/TEAM_INTERFACE.md) B 组条目与 [engine/CONTRACT.md](./engine/CONTRACT.md) §3。
> 状态：**v1.0（搭桥组已实现）**；字段冻结遵循「只加不改」，新增字段必须向后兼容旧界面。
> 参考实现：`bridge/session.py`（Python 侧）、`ui/CarrotTD/src/contract_session.h`（Qt 侧）、`bridge/mock_engine.py`（模拟引擎）。

---

## 1. 传输层（B3 / B4）

| 项 | 约定 |
|---|---|
| 通道 | 界面 ↔ 桥接层 ↔ 引擎子进程，双向按行传 UTF-8 JSON |
| 编码 | UTF-8 无 BOM；一行一条 JSON 对象；以 `\n` 结尾；**禁止 `\r`** |
| 单行上限 | **64 KB**（65536 字节，含换行前内容）；超限立即报错并断开 |
| stdout 独占 | 引擎 stdout **只允许协议 JSON 行**；日志、调试、告警一律走 stderr 或 `--log FILE` |
| stderr 分离 | **必须**单独接出，不得与 stdout 混流（见 §7 问题 1 的答复） |
| 缓冲 | 启动参数带 `-u` 或环境 `PYTHONUNBUFFERED=1`，每行写出即 flush |

非法行处理（R1 / D12）：语法错整行丢弃，不阻塞；连续 10 条 `bad_json` 则引擎输出 `engine_error(code="bad_stream")` 并以退出码 1 结束。语义错（`bad_command`）回一条 `info` 事件，**不是应答，桥接层不得同步等待**（B8）。

---

## 2. 进程生命周期（B1 / B2 / B6 / B7 / B9）

### 2.1 拉起（B1）

```text
工作目录 = 项目根（含 engine/）
命令     = python -X utf8 -u -m engine.main --stdio [--log <会话目录>/engine.log]
环境     = PYTHONUNBUFFERED=1
```

`--headless` 是纯命令行跑分模式，不读 stdin 协议，桥接层不使用。

### 2.2 启动顺序（B2 / B9）

```text
界面/桥接层                      引擎
    |--- HELLO ------------------->|
    |<-- HELLO_ACK ----------------|  2 秒内必须到达，校验 protocol_version == 1
    |--- start{level_id} --------->|
    |<-- map ----------------------|  仅 start 后发一次
    |<-- config -------------------|  仅 start 后发一次
    |<-- state (首帧) -------------|  进入 Playing
    |<-- state / event ... --------|  30 行/秒固定节拍
```

- 2 秒无 `HELLO_ACK` → 判「引擎未启动」；协议版本不一致 → 立即报错并提示版本。
- `start` 之后等待 `map` / `config` / 首帧 `state` 的超时建议 **5 秒**。
- **重开一局**（B9 / U7）：再发一次 `start{level_id}` 即可，引擎重发 `map`/`config`/首帧 `state`，world 与实体 ID 复位，**不重启子进程**；界面需清空上一局画面与本地缓存。

### 2.3 退出与崩溃（B6 / B7）

正常退出两条路径：

1. 发 `exit` → 引擎 emit `{"type":"BYE"}` → 退出码 0；
2. 界面关窗（关闭 stdin）→ 引擎读到 EOF 后 ≤1 秒自行退出 → 退出码 0。

桥接层兜底：先等 `BYE` 与进程结束（上限 1.5 秒）；仍未退出则 `terminate()`，**再等 1 秒**，超时 `kill()`（见 §7 问题 2）。

崩溃路径：引擎顶层捕获异常 → emit 一行 `engine_error` → 退出码 1；桥接层据此提示「引擎已退出」并允许重开。配置错误发 `engine_error(code="config_error")` 后退出码 2。

### 2.4 退出码

| 码 | 含义 |
|---|---|
| `0` | 正常退出（`exit` 或 stdin EOF） |
| `1` | 未捕获异常 / `bad_stream` / 功能未实现 |
| `2` | 配置错误（`ConfigError`）或 headless 建塔参数非法 |

---

## 3. 指令（界面 → 引擎）

所有指令均异步发送，**不等待回执**（U6）。字段类型严格：`int` 不接受 `bool` 或 `float`；`cell` 必须是 `[int, int]`。

| `type` | 参数 | 说明 |
|---|---|---|
| `HELLO` | — | 握手 |
| `start` | `level_id: int >= 1` | 开局 / 重开一局 |
| `place_tower` | `tower_type: str`, `cell: [x, y]` | 建塔 |
| `upgrade_tower` | `tower_id: int >= 1` | 升级 |
| `sell_tower` | `tower_id: int >= 1` | 出售 |
| `next_wave` | `wave_index: int >= 1` | 提前开下一波 |
| `set_speed` | `value: 1 \| 2 \| 3` | 倍速 |
| `pause` / `resume` | — | 暂停 / 继续（暂停时 `tick` 不增长，但允许建塔等指令） |
| `toggle_focus` | `target_kind: "enemy" \| "obstacle"`, `target_id: int >= 1` | 点击集火：同一目标再点取消，换目标切换；无效 ID 回 `info(bad_command)` |
| `exit` | — | 正常退出 |

除 `HELLO` / `start` / `exit` 外，仅 `RUNNING` 阶段接受玩法指令；其他阶段回 `info(code="bad_command")`。

---

## 4. 消息（引擎 → 界面）

| `type` | 字段 | 时机 |
|---|---|---|
| `HELLO_ACK` | `protocol_version: 1`, `engine_version: str` | 握手应答 |
| `map` | `id`, `name`, `grid{width,height}`, `path`, `start`, `end`；关卡 2 额外带 `routes`、`blocked` | `start` 后一次 |
| `config` | `towers[{type,name,icon,cost}]`, `enemies[{type,name,icon}]` | `start` 后一次 |
| `state` | 见 §5 | 30 行/秒（B5，允许界面丢帧只取最新一帧） |
| `kill` | `tick`, `enemy_id`, `enemy_type`, `gold`, `x`, `y` | 敌人被击杀 |
| `leak` | `tick`, `enemy_id`, `enemy_type`, `hp_damage`, `hp_left` | 敌人抵终点 |
| `wave` | `tick`, `wave`, `total` | 新一波开始 |
| `gold` | `tick`, `delta`, `total` | 金币变化（击杀 / 建塔 / 升级 / 出售 / 击毁障碍） |
| `obstacle_destroyed` | `tick`, `obstacle_id`, `kind`, `gold`, `x`, `y` | 可破坏障碍被击毁（v1.1；先发同额 `gold` 再发本条） |
| `result` | `tick`, `win`, `kills`, `leaks`, `gold_left`, `hp_left`, `duration_ticks` | 胜负已定，之后不再发 `state` |
| `info` | `code`, `tick`, `cell`(可选), `msg`(可选) | 非法指令或失败提示（B8） |
| `engine_error` | `code`, `msg` | 顶层异常，随后进程退出 |
| `BYE` | — | `exit` 的退出应答 |

`info.code` 取值：`too_poor` / `occupied` / `blocked` / `no_tower` / `max_level` / `bad_command` / `not_implemented` / `config_error` / `bad_stream` / `internal`。**事件顺序**：同一 tick 事件先于快照发出（D10）。

---

## 5. 状态快照 `state`

坐标一律为**格子中心**浮点并保留 2 位小数（U1）。旧字段冻结，只增不改。

```json
{
  "type": "state",
  "tick": 5,
  "gold": 200,
  "hp": 20,
  "wave": 0,
  "total_waves": 6,
  "paused": false,
  "speed": 1,
  "towers": [[1, "arrow", 5, 5, 1]],
  "enemies": [[7, "grunt", 1.23, 2.47, 9.88, 10.0]],
  "bullets": [[11, 1.24, 2.0, 7]],
  "focus": null,
  "obstacles": []
}
```

| 字段 | 类型 | 说明 |
|---|---|---|
| `towers` | 数组 | `[id, type, x, y, level]` |
| `enemies` | 数组 | `[id, type, x, y, hp, max_hp]` |
| `bullets` | 数组 | `[id, x, y, target_id]` |
| `focus` | 对象或 `null`（可选扩展） | 当前集火锁定 `{"kind": "enemy"\|"obstacle", "id": int}` |
| `total_waves` | int（v1.1 追加） | 本关总波数 |
| `obstacles` | 数组（可选扩展） | 可破坏障碍 `[{"id", "cell":[x,y], "size":[w,h], "kind", "hp", "max_hp", "gold"}]`；`kind ∈ rock/tree/fence/well` |

`focus`、`obstacles`、`total_waves` 与 `obstacle_destroyed` 都是 v1 向后兼容扩展（v1.1，2026-12-26 追加），旧界面忽略即可，不影响既有联调。`map` 消息字段未变：障碍物只从 `state.obstacles` 下发。

---

## 6. 坐标与画面语义（U1 / U3 / U4）

- 格子 `(x, y)` 原点**左上角**，x 向右、y 向下、从 0 开始；`cell` 用整数格索引。
- 引擎下发的 `x/y` 是**格子中心**浮点；像素换算只写在界面一个函数里：
  `pixel = grid_origin + (grid_x * cell_size, grid_y * cell_size)`；
  点击反算 `grid_x = (pixel_x - grid_origin_x) / cell_size` 后取整，越界拒绝。
- 合法性判定归引擎，界面只上报「点了哪格 + 选了哪种塔」，依据 `info` 给提示。
- 金币 / 血量 / 波次 / 结算一律以 `state` 与 `result` 为准，界面不自行累计。

---

## 7. 引擎侧两个问题的正式答复（TEAM_INTERFACE B 节）

### 问题 1：Qt `QProcess` 的 stderr 是否单独接出？

**是，必须单独接出。** 采用 `process.setProcessChannelMode(QProcess::SeparateChannels)`；Python 桥接层用 `stderr=subprocess.PIPE` 并由独立线程消费。stderr 写入会话目录的 `engine.log`，**绝不并入 stdout**；`readyReadStandardOutput` / reader 线程只解析 JSON 行。混流会导致日志污染协议解析，违反 B3。

### 问题 2：`terminate()` 后仍未退出，等待多久 `kill()`？

**1 秒。** 完整退出流程：发 `exit` → 等 `BYE` 与正常退出（上限 1.5 秒）→ 超时执行 `terminate()` → 再等 **1 秒** → 仍未退出则 `kill()`。Python 桥接层与 Qt 侧 `contract_session.h` 均已按此流程实现。

---

## 8. 联调日志与问题定位（C5）

每次连接由桥接层创建会话目录（默认 `logs/{uuid}/`，基准目录为可执行文件旁或项目根）：

- `received.jsonl`：原始 stdout 字节逐行留存，用于按 tick 对账；
- `engine.log`：引擎 `--log` 输出（或桥接层接出的 stderr），含 tick 号与告警。

联调记录应写明：提交号、引擎目录、关卡、操作、tick、会话目录、问题负责人与处理结果。

---

## 9. 桥接层使用

```bash
# 一键握手 + 开局 + 跑一条指令 + 正常退出（全部按 v1 协议）
python -m bridge.cli --level 1 --demo

# 回放自定义指令脚本（每行一条 JSON）
python -m bridge.cli --replay commands.jsonl

# 用模拟引擎替代真实引擎（与界面组 contract_mock.py 同源）
python -m bridge.cli --mock --demo
```

Python 侧编程接口见 `bridge/session.py` 的 `BridgeSession`，与 Qt 侧 `ContractSession` 行为对齐。
