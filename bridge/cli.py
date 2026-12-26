"""搭桥层命令行入口：一键握手、开局、回放指令、正常退出。

用法（在项目根目录执行）：
    python -m bridge.cli --demo
    python -m bridge.cli --replay commands.jsonl --level 2
    python -m bridge.cli --mock --demo
"""

from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

from .session import BridgeConfig, BridgeSession, BridgeError

DEFAULT_ROOT = Path(__file__).resolve().parents[1]


def _emit(msg: dict) -> None:
    print(json.dumps(msg, ensure_ascii=False), flush=True)


def _drain(session: BridgeSession, seconds: float) -> list[dict]:
    """收一小段时间的引擎消息，便于演示与回放观测。"""
    import time
    out: list[dict] = []
    deadline = time.monotonic() + seconds
    while True:
        remaining = deadline - time.monotonic()
        if remaining <= 0:
            break
        try:
            msg = session.read_message(timeout=remaining)
        except (TimeoutError, BridgeError):
            break
        _emit(msg)
        out.append(msg)
    return out


def run_demo(session: BridgeSession, level: int) -> int:
    ack = session.hello()
    _emit(ack)
    map_msg, config_msg, first_state = session.start_game(level)
    for msg in (map_msg, config_msg, first_state):
        _emit(msg)
    session.set_speed(1)
    session.pause()
    session.resume()
    session.toggle_focus("enemy", 999)  # 触发 info(bad_command)，验证异步事件不阻塞
    _drain(session, 0.25)
    code = session.close()
    print(f"SESSION OK: log={session.log_dir}, exit={code}", file=sys.stderr)
    return 0


def run_replay(session: BridgeSession, path: Path, level: int) -> int:
    session.hello()
    commands = []
    for line in path.read_text(encoding="utf-8").splitlines():
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        commands.append(json.loads(line))
    if not any(cmd.get("type") == "start" for cmd in commands):
        map_msg, config_msg, first_state = session.start_game(level)
        for msg in (map_msg, config_msg, first_state):
            _emit(msg)
    for cmd in commands:
        if cmd.get("type") == "exit":
            break
        if cmd.get("type") == "HELLO":
            continue
        session.send(cmd)
        _drain(session, 0.05)
    code = session.close()
    print(f"REPLAY OK: {len(commands)} commands, log={session.log_dir}, exit={code}", file=sys.stderr)
    return 0


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(prog="python -m bridge.cli", description="PROTOCOL v1 桥接层")
    parser.add_argument("--root", type=Path, default=DEFAULT_ROOT, help="项目根目录（含 engine/）")
    parser.add_argument("--level", type=int, default=1)
    parser.add_argument("--mock", action="store_true", help="使用模拟引擎而非真实引擎")
    parser.add_argument("--demo", action="store_true", help="跑一次标准握手+开局+指令+退出")
    parser.add_argument("--replay", type=Path, help="回放 JSONL 指令脚本")
    parser.add_argument("--log-dir", type=Path, help="会话日志父目录，默认 <root>/logs")
    args = parser.parse_args(argv)

    config = BridgeConfig(root=args.root, mock=args.mock, log_dir=args.log_dir)
    try:
        with BridgeSession(config) as session:
            if args.replay:
                return run_replay(session, args.replay, args.level)
            return run_demo(session, args.level)
    except BridgeError as exc:
        print(f"BRIDGE ERROR: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
