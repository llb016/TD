"""搭桥层契约测试：PROTOCOL v1 / TEAM_INTERFACE B1–B10。"""

from __future__ import annotations

import json
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

from bridge.session import (
    BridgeConfig,
    BridgeError,
    BridgeSession,
    EngineExitedError,
    HandshakeError,
    ProtocolError,
)

ROOT = Path(__file__).resolve().parents[1]


class Fixture(unittest.TestCase):
    def setUp(self) -> None:
        self.tmp = Path(tempfile.mkdtemp())

    def tearDown(self) -> None:
        shutil.rmtree(self.tmp, ignore_errors=True)

    def config(self, **kwargs) -> BridgeConfig:
        kwargs.setdefault("root", ROOT)
        kwargs.setdefault("log_dir", self.tmp / "logs")
        return BridgeConfig(**kwargs)

    def fake_script(self, body: str) -> tuple[str, ...]:
        path = self.tmp / "fake_engine.py"
        path.write_text(body, encoding="utf-8")
        return (sys.executable, "-X", "utf8", "-u", str(path))


class TestRealEngineBridge(Fixture):
    """真实引擎端到端：握手、开局、stdout 独占、stderr 分离、重开、退出。"""

    def test_hello_start_close_and_logs(self) -> None:
        with BridgeSession(self.config(extra_args=("-v",))) as session:
            ack = session.hello()
            self.assertEqual(ack["protocol_version"], 1)
            self.assertIn("engine_version", ack)

            map_msg, config_msg, state = session.start_game(1)
            self.assertEqual(map_msg["name"], "第一关·林间小道")
            self.assertEqual([t["type"] for t in config_msg["towers"]], ["arrow", "slow", "bomb"])
            self.assertEqual(state["type"], "state")
            self.assertEqual(state["gold"], 200)
            self.assertIn("focus", state)
            self.assertIn("obstacles", state)

            pid = session.process.pid
            map2, _, state2 = session.restart_game(1)
            self.assertEqual(session.process.pid, pid)  # B9：重开不重启进程
            self.assertEqual(map2["id"], 1)
            self.assertEqual(state2["tick"], 0)

            session.place_tower("arrow", (5, 5))
            session.pause()
            session.resume()
            session.toggle_focus("enemy", 999)
            seen = []
            for _ in range(40):
                try:
                    seen.append(session.read_message(timeout=0.5))
                except (TimeoutError, EngineExitedError):
                    break
                if any(m["type"] == "info" and m["code"] == "bad_command" for m in seen):
                    break
            self.assertTrue(any(m["type"] == "info" and m["code"] == "bad_command" for m in seen))

            log_dir = session.log_dir
            code = session.close()
            self.assertEqual(code, 0)

        # B3 / B4 / C5：原始 stdout 全为纯 JSON 行，无 CR；stderr 单独留档
        raw_lines = log_dir.joinpath("received.jsonl").read_bytes().splitlines()
        self.assertTrue(raw_lines)
        for line in raw_lines:
            self.assertNotIn(b"\r", line)
            obj = json.loads(line.decode("utf-8"))
            self.assertIsInstance(obj, dict)
        self.assertTrue(log_dir.joinpath("engine.log").is_file())
        self.assertTrue(log_dir.joinpath("engine.log").stat().st_size > 0)

    def test_mock_engine(self) -> None:
        with BridgeSession(self.config(mock=True)) as session:
            ack = session.hello()
            self.assertEqual(ack["protocol_version"], 1)
            map_msg, _, state = session.start_game(1)
            self.assertEqual(map_msg["name"], "第一关·林间小道")
            self.assertEqual(state["gold"], 200)
            self.assertEqual(session.close(), 0)

    def test_stdin_eof_exits_cleanly(self) -> None:
        session = BridgeSession(self.config()).start_process()
        session.hello()
        session.start_game(1)
        session.process.stdin.close()
        self.assertEqual(session.close(), 0)


class TestProtocolFailures(Fixture):
    """异常路径：版本不匹配、超时、非法行、崩溃、terminate/kill 兜底。"""

    def test_version_mismatch(self) -> None:
        command = self.fake_script(
            'import sys,json\n'
            'sys.stdout.reconfigure(newline="\\n")\n'
            'for line in sys.stdin:\n'
            '  if json.loads(line)["type"]=="HELLO":\n'
            '    print(json.dumps({"type":"HELLO_ACK","protocol_version":99}),flush=True)\n'
        )
        with BridgeSession(self.config(command=command)) as session:
            with self.assertRaises(HandshakeError):
                session.hello()

    def test_handshake_timeout(self) -> None:
        command = self.fake_script("import time; time.sleep(10)\n")
        with BridgeSession(self.config(command=command, hello_timeout=0.3, kill_grace=0.2)) as session:
            with self.assertRaises(HandshakeError):
                session.hello()

    def test_cr_in_stdout_rejected(self) -> None:
        command = self.fake_script(
            'import sys\n'
            'sys.stdout.buffer.write(b"{\\"type\\":\\"HELLO_ACK\\",\\"protocol_version\\":1}\\r\\n")\n'
            'sys.stdout.buffer.flush()\n'
            'import time; time.sleep(10)\n'
        )
        with BridgeSession(self.config(command=command, hello_timeout=1.0, kill_grace=0.2)) as session:
            with self.assertRaises(ProtocolError):
                session.hello()

    def test_line_over_limit_rejected(self) -> None:
        command = self.fake_script(
            'import sys\n'
            'sys.stdout.buffer.write(b"{\\"type\\":\\"HELLO_ACK\\",\\"pad\\":\\"" + b"x"*70000 + b"\\"}\\n")\n'
            'sys.stdout.buffer.flush()\n'
            'import time; time.sleep(10)\n'
        )
        with BridgeSession(self.config(command=command, hello_timeout=1.0, kill_grace=0.2)) as session:
            with self.assertRaises(ProtocolError):
                session.hello()

    def test_engine_error_is_reported(self) -> None:
        command = self.fake_script(
            'import sys,json\n'
            'sys.stdout.reconfigure(newline="\\n")\n'
            'for line in sys.stdin:\n'
            '  if json.loads(line)["type"]=="HELLO":\n'
            '    print(json.dumps({"type":"engine_error","code":"internal","msg":"boom"}),flush=True)\n'
            '    sys.exit(1)\n'
        )
        with BridgeSession(self.config(command=command)) as session:
            with self.assertRaises(EngineExitedError):
                session.hello()

    def test_terminate_then_kill_grace(self) -> None:
        # 忽略 SIGTERM 的进程：close() 必须在 terminate + kill_grace 后收掉它
        command = self.fake_script(
            'import signal,time\n'
            'signal.signal(signal.SIGTERM, signal.SIG_IGN)\n'
            'time.sleep(30)\n'
        )
        session = BridgeSession(self.config(command=command, bye_timeout=0.2, kill_grace=0.3)).start_process()
        with self.assertRaises(EngineExitedError):
            session.close()
        self.assertIsNotNone(session.process)
        self.assertIsNotNone(session.process.returncode)


if __name__ == "__main__":
    unittest.main()
