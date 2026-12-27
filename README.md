# Qt 塔防大作业

![UI](https://img.shields.io/badge/UI-Qt%206%20%2F%20C%2B%2B17%20%2F%20CMake-41CD52) ![Campaign](https://img.shields.io/badge/Mode-%E5%9B%9B%E5%85%B3%E8%BF%9E%E9%97%AF-orange) ![Tests](https://img.shields.io/badge/Tests-202%20passing-brightgreen)

> **当前成品：`ui/CarrotTD/` 下的 Qt 6 / C++17 四关连闯版**，无需 Python，双击 `CarrotTD.exe` 即可游玩。按 **F9** 输入指令代码 `TD1` ~ `TD4`（`GO1` ~ `GO4` 同效）直接跳关；每关独立满血开局，失守后可从本关 **第 1 波重新开始**；关卡增益 **全局生效**，第 4 关最终波迎战 **双首领**。详见 [闯关版说明.txt](闯关版说明.txt)。
>
> 下方保留三人协作时期的 Python 引擎、行协议契约与桥接联调说明；`--contract` 模式仍可使用这套接口。

桌面塔防游戏：Qt 做界面，Python 做游戏逻辑，中间由桥接层按行传 JSON 把两边连起来。

最小闭环是 **1 张地图、2 种塔、2 种敌人、3 波**，之后靠改配置加内容，不改代码；现已扩到 **2 关、3 种塔（箭塔 / 冰塔 / 南瓜炮）、3 种敌人、每关 6 波**。
完整分工、时间线与协作规则见课程下发的团队分工大纲（**不在本仓库内**，向组长索取）。

---

## 目录结构

```
PROTOCOL.md              协议 v1 规范（搭桥组产出，含进程周期与退出语义）
engine/                  游戏引擎（Python，只用标准库）
  main.py                入口：stdio 模式与 headless 模式
  CONTRACT.md            引擎内部契约（接口签名、配置字段、健壮性、玩法细则）
  config/                四份配置：map / tower / enemy / wave
  core/                  世界状态、主循环、波次、传送阵、地图几何、实体、战斗、点击集火
  protocol/              指令解析、事件、每帧快照
  tools/                 命令行工具
bridge/                  搭桥层（Python 侧参考实现）
  session.py             BridgeSession：进程管理、握手、流分离、超时兜底、日志落盘
  cli.py                 一键联调 / JSONL 回放
  mock_engine.py         模拟引擎入口（与界面组 contract_mock.py 同源）
ui/CarrotTD/             Qt 界面工程（CMake / Qt 6，含四关连闯版全部源码与贴图）
  src/campaign.h         四关连闯、关卡独立与全局增益逻辑
  src/interface_demo.cpp 界面窗口、F9 跳关弹窗与失败重试按钮
  src/campaign_test.inl  --campaign-test 自动化验证（含跳关、重开与双首领）
闯关版说明.txt            四关连闯玩法、首领技能与快捷指令
docs/
  TEAM_INTERFACE.md      三组之间的接口约定（坐标语义、进程生命周期、退出语义）
  UI_HANDOFF.md          界面组交接说明
tests/                   契约、L1/L2、传送阵、点击集火、搭桥层测试
```

---

## 环境

| 项 | 版本 | 说明 |
|---|---|---|
| Python | **3.10 及以上**（实测 3.12） | 引擎不使用任何第三方库，无需 `pip install` |
| 操作系统 | Windows / Linux / macOS | 仓库统一 LF 换行（见 `.gitattributes`） |
| Qt | 6.10.2（界面组本机，Qt 6 Desktop MinGW / C++17） | 三组保持一致；本机 6.11.2 编译亦通过 |

## 快速开始

在**项目根目录**执行（不要在 `engine/` 里执行）：

```bash
# 1. 跑契约测试，全绿才算环境通了
python -B -m unittest discover -s tests

# 2. 以 stdio 模式启动引擎（界面/桥接层用的就是这个）
python -m engine.main --stdio

# 3. 命令行跑分：不开界面跑完全部波次（当前每关 6 波），打印 WIN / LOSE
python -m engine.main --headless --level 1 --seed 0

# 4. 不知道协议怎么发？用回放工具把一串指令喂给引擎并打印响应
python -m engine.tools.stdio_replay

# 5. 搭桥层一键联调（握手 → 开局 → 指令 → 正常退出，日志落 logs/<uuid>/）
python -m bridge.cli --demo
python -m bridge.cli --level 2 --demo        # 春芽秘径（双传送阵）
python -m bridge.cli --mock --demo           # 用模拟引擎替代真实引擎
```

## 引擎用法

### stdio 模式（与界面通信）

每行一条 JSON，从 stdin 读指令、往 stdout 写消息。**stdout 只放协议行**，日志一律走 stderr。

```bash
echo '{"type":"HELLO"}' | python -m engine.main --stdio
# {"type":"HELLO_ACK","protocol_version":1,"engine_version":"0.1.0"}
```

指令与消息的字段见 [PROTOCOL.md](./PROTOCOL.md)、[docs/TEAM_INTERFACE.md](./docs/TEAM_INTERFACE.md) 与 [engine/CONTRACT.md](./engine/CONTRACT.md) §3。

### headless 模式（不开界面跑分）

```bash
python -m engine.main --headless --level 1 --seed 0 --max-ticks 20000
```

固定 `--seed` 可复现同一局结果；`--log FILE` 把日志写到文件，便于三方按 tick 对账。

### 常用参数

| 参数 | 说明 |
|---|---|
| `--level N` | 关卡编号，对应 `engine/config/map.json` 的 `id` |
| `--seed N` | 随机种子，默认 0（可复现） |
| `--config-dir DIR` | 配置目录，默认 `engine/config` |
| `--log FILE` | 日志写文件（默认 stderr） |
| `-v` | 打开 debug 日志 |

退出码：`0` 正常 / `1` 未捕获异常 / `2` 配置错误（详见 CONTRACT §8 的 I4）。

---

## 当前进度

| 模块 | 状态 |
|---|---|
| 协议层、配置加载与校验、入口与状态机、无界面工具 | 完成 |
| L1 地图几何、实体、战斗结算、点击集火 | 完成 |
| L2 波次调度、30Hz 主循环、金币/生命结算、胜负判定 | 完成 |
| 关卡 2「春芽秘径」双传送阵与双刷怪路线 | 完成 |
| 数值平衡与可破坏障碍（v1.1）：每关 6 波 + 首波 6 秒准备期、3 种敌人（新增重甲「胖墩」）、地图障碍可集火打掉换金币并腾格 | 完成（2026-12-26，见 `CONTRACT.md` §3/§4 增补） |
| 三种炮台（v1.2）：箭塔（单体）、冰塔（减速）、**南瓜炮**（`bomb`，90 金，抛射命中后对 1.1 格内其它敌人溅射 50% 伤害，升级 70/100） | 完成（2026-12-26，见 `CONTRACT.md` §4.2/§9.1） |
| Qt 界面与搭桥层（PROTOCOL v1、QProcess 会话、点击集火、Python 桥接会话） | 完成 |
| 全部测试 | **202 项全绿**（`python -B -m unittest discover -s tests`） |
| 契约签字冻结 | **已冻结 v1.0（2026-12-26）**，三组逐条确认完成（`CONTRACT.md` §1/§8/§9/§10 与 `TEAM_INTERFACE.md` B/U 全部 √） |
| CI workflow | 已配置（`.github/workflows/ci.yml`：Python 3.10/3.13 引擎与桥接 + Qt 三项冒烟） |

关卡回归：`python -B -m engine.tools.headless_run --regression`（第一关三档：不建塔判负、两座不升级的箭塔判负、会升级并打障碍的自动打法判胜，均要求打满 6 波）。

Qt 界面冒烟（需 Qt 6 与 CMake，先构建再 `ctest`）：

```bash
cmake -S ui/CarrotTD -B build/qt -DCMAKE_BUILD_TYPE=Release
cmake --build build/qt --parallel 4
ctest --test-dir build/qt --output-on-failure
```

三项为 `carrot_smoke`（本地演示）、`carrot_contract`（模拟引擎）、`carrot_focus`（真实引擎点击集火）；关卡 2 传送阵另可带 `CARROTTD_ENGINE_ROOT` 手动运行 `--portal-smoke`。

---

## 协作规则

1. **先定协议再写码**：接口没冻结前不写依赖对方的代码。
2. **每天合并一次**：在各自分支开发，当天合并到 `main`，冲突当天解决。
3. **合并前必须跑测试**：`python -B -m unittest discover -s tests` 全绿；push 与 PR 会自动触发 [CI](./.github/workflows/ci.yml) 复验 Python 引擎/桥接与 Qt 界面冒烟。
4. **数值进配置**：塔、敌人、波次的数值只放 `engine/config/*.json`，加内容不改代码。
5. **契约变更走流程**：改 `engine/CONTRACT.md` 必须同时改 `tests/test_contract.py`，并经另一人 review。
6. **图片先不用管**：第一版用色块和简单图形，跑通了再考虑美术。
