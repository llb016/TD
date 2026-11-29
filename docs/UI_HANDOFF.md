# Qt 界面组交接

界面工程在 [ui/CarrotTD](../ui/CarrotTD/README.md)。用 Qt Creator 打开其中的 CMakeLists.txt，选 Qt 6 Desktop MinGW 套件构建。普通入口打开三张本地演示地图。首轮团队联调使用参数 --contract，关卡 1「林间小道」。构建完成后可双击工程目录内相应的联调脚本。使用外部构建目录时设置 CARROTTD_EXE 为生成的程序路径。

## 给搭桥组

界面已有 QProcess 参考实现，位于 src/contract_session.h。请确认接入团队桥接实现的安排。启动后发 HELLO，校验协议版本 1，再发 start。按 map、config、首帧 state 顺序进入游戏。命令含建塔、升级、出售、提前开波、倍速、暂停、继续、退出。结束后复用进程重开；关窗检查 BYE 和退出码。模拟服务使用逐行 UTF-8 JSON、LF 换行，出售按已投入总额的 60% 向下取整。请在队友机器验证从源码构建、脚本寻址、Python 子进程回收及异常重连。

## 给逻辑组

请提供能输出首帧的引擎提交号。此前 D 盘团队引擎实测返回 info(code=not_implemented)，位置为 Grid.__init__，因此真实三波尚未验收。正式数据以 state 和 result 为准，info 请提供 code、可选 cell 和 msg。地图和塔采用整数格索引，敌人、子弹位置使用连续格坐标。请共同验证三波中建塔扣费、出售退款、同 tick 事件先于快照、暂停期间指令、倍速与重新开局。

## 联调记录

本机已通过本地界面与模拟三波冒烟测试。Qt 在可执行程序旁的 logs/会话编号/received.jsonl 保存原始行，真实模式同时传 --log 生成 engine.log。记录测试提交号、引擎目录、tick、操作与实际结果，双方据此定位。三组仍须共同确认环境、联调时段与协议冻结。多入口、传送门及旋转平台属于本地三关扩展，接入真实引擎前需另行约定字段。
