# Qt 界面组交接

界面工程在 [ui/CarrotTD](../ui/CarrotTD/README.md)。用 Qt Creator 打开其中的 CMakeLists.txt，选 Qt 6 Desktop MinGW 套件构建。普通入口打开三张本地演示地图。首轮团队联调使用参数 --contract，关卡 1「林间小道」。构建完成后可双击工程目录内相应的联调脚本。使用外部构建目录时设置 CARROTTD_EXE 为生成的程序路径。

## 给搭桥组

界面已有 QProcess 参考实现，位于 src/contract_session.h。搭桥组已按该实现交付 [PROTOCOL.md](../PROTOCOL.md) 与 Python 侧 `bridge/session.py`（行为对齐：HELLO 握手校验协议版本 1、SeparateChannels 分离 stderr、64KB 行上限、1 秒 terminate/kill 兜底、复用进程重开、会话日志落盘）。启动后发 HELLO，校验协议版本 1，再发 start，按 map、config、首帧 state 顺序进入游戏。命令含建塔、升级、出售、提前开波、倍速、暂停、继续、退出，以及新增的 `toggle_focus`。模拟服务使用逐行 UTF-8 JSON、LF 换行，出售按已投入总额的 60% 向下取整；Python 入口 `python -m bridge.mock_engine` 与本目录 contract_mock.py 同源。

## 给逻辑组

L1/L2 与关卡 2 传送阵已合入 main，真实波次回归通过（`python -B -m engine.tools.headless_run --regression`；2026-12-26 起改为每关 6 波的三档回归：不建塔判负、两座不升级箭塔判负、自动升级并打障碍判胜）。正式数据以 state 和 result 为准，info 提供 code、可选 cell 和 msg。地图和塔采用整数格索引，敌人、子弹位置使用连续格坐标。点击集火已接入：`toggle_focus` 指令与 `state.focus` / `state.obstacles` 为向后兼容扩展，旧界面忽略新字段即可。请共同验证三波中建塔扣费、出售退款、同 tick 事件先于快照、暂停期间指令、倍速与重新开局。

## 联调记录

Qt 在可执行程序旁的 logs/会话编号/received.jsonl 保存原始行，真实模式同时传 --log 生成 engine.log。记录测试提交号、引擎目录、tick、操作与实际结果，双方据此定位。

## 春芽秘径传送阵

真实关卡 `level_id=2` 支持两个刷怪入口。进入上一段路线的末格便传送到下一段的首格，怪物保持原 ID、血量和减速计时。传送消耗零行走距离，两门之间的空格按原规则判断能否建塔。

传送关的 `map` 报文额外发送 `routes` 和 `blocked`。`routes` 是形如 `{"id":"upper","legs":[[[0,1],[9,1]],[[11,8],[17,8],[17,4],[9,4]]]}` 的对象数组。Qt 分段绘制道路，并为相邻路段端点配对标记传送门。协议版本和原 `state` 数组保持兼容。旋转平台仍由本地演示运行。

设置 `CARROTTD_ENGINE_ROOT` 指向仓库根目录后，运行 `CarrotTD --portal-smoke` 可检查真实关卡的四个传送门、入口建塔拒绝和两条路线的传送坐标。
