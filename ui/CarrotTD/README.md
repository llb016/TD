# 保卫萝卜 Qt 界面

## 四关连闯版（默认入口）

不带联调参数启动时进入 `campaign.h` 的四关连闯：溪谷折径 → 春芽秘径 → 双翼回廊 → 云顶折桥，全 C++17 / Qt 6 Widgets 实现，不依赖 Python。

- **F9 跳关指令**：按 F9 输入 `TD1` / `TD2` / `TD3` / `TD4`（或 `GO1` ~ `GO4`，大小写不敏感）直接跳到对应关并补满生命、保留本轮增益与护盾。
- **失败波次重试**：每波开始保存检查点（炮台、金币、障碍、坍塌与护盾状态）；失守后结算页提供「从第 N 波重新开始」，不必从头连闯。
- `--campaign-test`：无头自动化验证四关数值、首领、跳关与检查点重试，并输出测试截图（返回值 0 为通过）。

## 运行与联调

- 双击 play/CarrotTD.exe 进入本地三关演示。春芽秘径、双翼回廊、溪谷折径均使用静态怪物预览，可手动切换波次。
- 双击“联调-模拟引擎.cmd”，选择林间小道后，Qt 自动启动随程序提供的 Python 模拟服务。
- 双击“联调-真实引擎.cmd”，然后选择「林间小道」或「春芽秘径」。新版真实引擎支持春芽秘径的两对传送阵。脚本会向上查找本仓库的 engine/main.py。其他机器可将 CARROTTD_ENGINE_ROOT 指向含 engine 文件夹的目录。
- Qt Creator 的运行参数设为 --contract 即可进入联调模式。在运行环境中指定 CARROTTD_ENGINE_ROOT 可接真实引擎，留空使用模拟服务。
- 桌面分发包：若可执行文件同目录（或其上级）存在 `source/engine/main.py`，启动时自动把该目录设为 `CARROTTD_ENGINE_ROOT` 并进入真实引擎联调模式，双击即可游玩；`--contract-smoke` 仍强制走模拟服务。

## 本机环境

Python 3.10.11、Qt 6.10.2、Qt Creator 20.0.1、MinGW 13.1，CMake 工程使用 C++17。该记录供三组核对，其他成员的环境由本人确认。

## 数据交接

格索引从左上角 (0,0) 开始。设地图外框左上角为 O，格边长为 S，炮塔格 (i,j) 的中心像素为 O + S × (i+0.5,j+0.5)。敌人和子弹的连续坐标 (x,y) 对应 O + S × (x,y)。界面已有的 gridTransform 以首格中心为平移原点，快照保留引擎的原始浮点位置，绘制实体时由 entityPosition 统一减 (0.5,0.5)。点击取 floor((pixel−O)/S)，拒绝越界点。

联调模式将玩家选择发给引擎，由引擎裁决建造、升级和出售。HUD 读取 state，结算读取 result。结算后再次 start 复用进程，发送前清空实体、选中格、配置与显示缓存。

点击怪物或障碍可发送 `toggle_focus`（`target_kind` / `target_id`），state 中的 `focus` 与 `obstacles` 会回显锁定状态并在场景里高亮；再次点击同一目标或点「取消集火」解锁。地图上的石头、小树、栅栏、水井是可破坏障碍（`state.obstacles[].kind` 决定贴图）：被塔打到会显示血条，击毁后收到 `obstacle_destroyed` 并加金币、腾出建塔格。HUD 的「第 x / y 波」与「开始下一波」按钮读 `state.total_waves`；首波开始前有 6 秒准备时间，点「开始下一波」可提前开怪。建塔栏按引擎 `config` 下发的顺序列出三种炮台：箭塔（`arrow`）、冰塔（`slow`）、南瓜炮（`bomb`，贴图 `:/battle/tower_bomb.png`，命中后对落点周围小怪造成溅射伤害）。升级价格从引擎的 `tower.json` 读取。退出流程按 PROTOCOL v1：发 `exit` → 等 `BYE`（1.5 秒）→ `terminate()` → 1 秒 → `kill()`。

## 问题定位与团队安排

每次连接的原始 stdout 字节保存在 play/logs/会话编号/received.jsonl。真实引擎同时接收 --log 参数，在同一目录写 engine.log。按报文中的 tick 比对，同一 tick 可以有多条事件。握手或首帧前的问题应按报文顺序定位。用 Qt Creator 或构建目录的程序运行时，logs 位于可执行文件旁。

第 3 周起，三组需共同确认每日联调时段。记录日期、参与人、关卡、操作、tick、会话目录、问题负责人和处理结果。实际时段、出席情况及签字以团队确认为准。

## 构建与检查

使用 Qt Creator 打开 CMakeLists.txt，选择 Qt 6 Desktop MinGW 套件并构建。Qt Multimedia 为可选模块：装了就用 `QSoundEffect` 播放音频，没装（如 Qt 6.5.3 MinGW 套件）则自动退回 Windows MCI 播放资源 WAV。已在 Qt 6.11.2 与 Qt 6.5.3 两套环境下编译并通过全部检查。

CTest 注册五项检查：`carrot_campaign`（`--campaign-test`，四关连闯、首领、跳关与检查点重试）、`carrot_smoke`（`--smoke`，本地界面、弹窗和快捷键）、`carrot_contract`（`--contract-smoke`，模拟进程、建塔拒绝、状态、结算、复用进程重开与关窗，需清空 CARROTTD_ENGINE_ROOT）、`carrot_focus`（`--focus-smoke`，真实引擎点击集火锁定与取消，需 CARROTTD_ENGINE_ROOT 指向仓库根）。关卡 2 传送阵另可带 CARROTTD_ENGINE_ROOT 手动运行 `--portal-smoke`。

联调脚本优先启动 play 中的交付版，也可识别项目内 build* 目录及其 Debug、Release、RelWithDebInfo 子目录的构建结果。Qt Creator 使用外部构建目录时，可将 CARROTTD_EXE 指向实际生成的 CarrotTD.exe。真实模式会向上寻找含 engine/main.py 的团队仓库根目录，CARROTTD_ENGINE_ROOT 可显式指定其他位置。
