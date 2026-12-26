"""Python 侧桥接会话（PROTOCOL v1，对应 TEAM_INTERFACE B1–B10）。

职责：
- 按 B1 拉起引擎子进程，stdout / stderr 严格分离（B3）
- 按 B2 握手并校验协议版本，按 B9 开局/重开一局
- 按 B4 校验 UTF-8 / LF / 单行 <= 64KB 协议行
- 按 B6 / B7 处理退出与崩溃：exit → BYE → terminate() → 1 秒 → kill()
- 按 C5 把原始 stdout 行与 stderr 日志落盘，便于按 tick 对账

引擎 stdout 只放协议 JSON；本模块所有诊断信息只写 stderr 或会话目录，
绝不往 stdout 写非协议内容（调用方可放心把 stdout 当 protobuf 流使用）。
"""

from __future__ import annotations

import json
import os
import queue
import subprocess
import sys
import threading
import uuid
from collections import deque
from dataclasses import dataclass, field
from pathlib import Path
from typing import Any, Iterator

PROTOCOL_VERSION = 1
DEFAULT_ROOT = Path(__file__).resolve().parents[1]
MOCK_SCRIPT = DEFAULT_ROOT / "ui" / "CarrotTD" / "src" / "contract_mock.py"


class BridgeError(RuntimeError):
    """桥接层通用错误。"""


class HandshakeError(BridgeError):
    """握手超时或协议版本不匹配（B2）。"""


class ProtocolError(BridgeError):
    """协议行非法：长度、编码、换行或 JSON 形状错误（B4）。"""


class EngineExitedError(BridgeError):
    """引擎意外退出（B7）。"""

    def __init__(self, message: str, returncode: int | None = None) -> None:
        super().__init__(message)
        self.returncode = returncode


@dataclass
class BridgeConfig:
    root: Path = field(default_factory=lambda: DEFAULT_ROOT)
    python: str = field(default_factory=lambda: sys.executable)
    mock: bool = False
    hello_timeout: float = 2.0
    start_timeout: float = 5.0
    bye_timeout: float = 1.5
    kill_grace: float = 1.0          # B 节问题 2：terminate() 后等 1 秒再 kill()
    max_line_bytes: int = 65536      # B4：单行上限 64KB
    log_dir: Path | None = None
    extra_args: tuple[str, ...] = ()
    command: tuple[str, ...] | None = None  # 覆盖启动命令（测试/自定义部署）
    env: dict[str, str] | None = None


class BridgeSession:
    """一个引擎进程对应一个会话；支持重开一局而不重启进程（B9）。"""

    def __init__(self, config: BridgeConfig | None = None) -> None:
        self.config = config or BridgeConfig()
        self.config.root = Path(self.config.root).resolve()
        self.process: subprocess.Popen | None = None
        self.log_dir: Path | None = None
        self.received_log: Path | None = None
        self.engine_log: Path | None = None
        self.messages: queue.Queue[dict | BaseException] = queue.Queue()
        self.stderr_tail: deque[str] = deque(maxlen=200)
        self._raw_log = None
        self._engine_log = None
        self._stdout_thread: threading.Thread | None = None
        self._stderr_thread: threading.Thread | None = None
        self._lock = threading.Lock()
        self._closed = False
        self._faulted = False
        self._command: list[str] = []

    # ---------------------------------------------------------------- 生命周期

    def _prepare_logs(self) -> None:
        base = self.config.log_dir or (self.config.root / "logs")
        self.log_dir = Path(base) / uuid.uuid4().hex
        self.log_dir.mkdir(parents=True, exist_ok=True)
        self.received_log = self.log_dir / "received.jsonl"
        self.engine_log = self.log_dir / "engine.log"
        self._raw_log = self.received_log.open("wb")
        self._engine_log = self.engine_log.open("wb")

    def _build_command(self) -> list[str]:
        if self.config.command:
            return list(self.config.command)
        if self.config.mock:
            return [
                self.config.python, "-X", "utf8", "-u",
                str(MOCK_SCRIPT), *self.config.extra_args,
            ]
        return [
            self.config.python, "-X", "utf8", "-u",
            "-m", "engine.main", "--stdio",
            "--log", str(self.engine_log),
            *self.config.extra_args,
        ]

    def start_process(self) -> "BridgeSession":
        """按 B1 拉起子进程；stdout 与 stderr 各自独立管道（B3）。"""
        with self._lock:
            if self.process is not None:
                raise BridgeError("引擎进程已启动")
            self._prepare_logs()
            env = dict(os.environ)
            env["PYTHONUNBUFFERED"] = "1"
            if self.config.env:
                env.update(self.config.env)
            self._command = self._build_command()
            try:
                self.process = subprocess.Popen(
                    self._command,
                    cwd=str(self.config.root),
                    env=env,
                    stdin=subprocess.PIPE,
                    stdout=subprocess.PIPE,
                    stderr=subprocess.PIPE,
                    bufsize=0,
                )
            except OSError as exc:
                self._close_logs()
                raise BridgeError(f"无法启动引擎：{exc}") from exc

            self._stdout_thread = threading.Thread(
                target=self._read_stdout, name="bridge-stdout", daemon=True
            )
            self._stderr_thread = threading.Thread(
                target=self._read_stderr, name="bridge-stderr", daemon=True
            )
            self._stdout_thread.start()
            self._stderr_thread.start()
        return self

    def _read_stdout(self) -> None:
        assert self.process is not None and self.process.stdout is not None
        stream = self.process.stdout
        try:
            for raw in iter(stream.readline, b""):
                if self._raw_log is not None:
                    self._raw_log.write(raw)
                    self._raw_log.flush()
                try:
                    self.messages.put(self._parse_line(raw))
                except ProtocolError as exc:
                    self.messages.put(exc)
                    self._terminate_now()
                    return
        except (OSError, ValueError) as exc:
            self.messages.put(ProtocolError(f"读取 stdout 失败：{exc}"))
        finally:
            code = self.process.poll()
            if code is None:
                code = self.process.wait(timeout=1)
            self.messages.put(EngineExitedError(f"引擎已退出，退出码 {code}", code))

    def _parse_line(self, raw: bytes) -> dict:
        """B4：UTF-8 无 BOM、单行 <= 64KB、LF 结尾、JSON 对象。"""
        if len(raw.rstrip(b"\n")) > self.config.max_line_bytes:
            raise ProtocolError("引擎报文超过单行上限")
        if b"\r" in raw:
            raise ProtocolError("引擎报文包含 CR，违反 LF 约定")
        if raw.startswith(b"\xef\xbb\xbf"):
            raise ProtocolError("引擎报文包含 UTF-8 BOM")
        try:
            text = raw.decode("utf-8")
        except UnicodeDecodeError as exc:
            raise ProtocolError(f"引擎报文不是合法 UTF-8：{exc}") from exc
        try:
            obj = json.loads(text)
        except json.JSONDecodeError as exc:
            raise ProtocolError(f"引擎报文不是合法 JSON：{exc.msg}") from exc
        if not isinstance(obj, dict) or not isinstance(obj.get("type"), str):
            raise ProtocolError("引擎报文必须是含字符串 type 的 JSON 对象")
        return obj

    def _read_stderr(self) -> None:
        assert self.process is not None and self.process.stderr is not None
        for raw in iter(self.process.stderr.readline, b""):
            if self._engine_log is not None:
                self._engine_log.write(raw)
                self._engine_log.flush()
            self.stderr_tail.append(raw.decode("utf-8", errors="replace").rstrip())

    def _close_logs(self) -> None:
        for handle in (self._raw_log, self._engine_log):
            if handle is not None:
                try:
                    handle.close()
                except OSError:
                    pass
        self._raw_log = None
        self._engine_log = None

    def _ensure_running(self) -> None:
        if self.process is None or self.process.poll() is not None:
            raise EngineExitedError("引擎未运行或已退出", self.process.poll() if self.process else None)

    # ---------------------------------------------------------------- 消息

    def read_message(self, timeout: float | None = None) -> dict:
        """读取下一条协议消息；非法行或引擎退出时抛异常。"""
        try:
            item = self.messages.get(timeout=timeout)
        except queue.Empty as exc:
            raise TimeoutError("等待引擎消息超时") from exc
        if isinstance(item, BaseException):
            self._faulted = True
            raise item
        return item

    def iter_messages(self, timeout: float | None = None) -> Iterator[dict]:
        while True:
            yield self.read_message(timeout=timeout)

    def send(self, cmd: dict[str, Any]) -> None:
        """发送一条指令（B4）；调用方不等待应答（U6）。"""
        self._ensure_running()
        assert self.process is not None and self.process.stdin is not None
        text = json.dumps(cmd, ensure_ascii=False, separators=(",", ":"))
        if "\n" in text or "\r" in text:
            raise ValueError("指令不得包含换行")
        payload = (text + "\n").encode("utf-8")
        if len(payload) > self.config.max_line_bytes:
            raise ValueError("指令超过 64KB 上限")
        try:
            self.process.stdin.write(payload)
            self.process.stdin.flush()
        except (OSError, BrokenPipeError) as exc:
            raise EngineExitedError(f"写入引擎 stdin 失败：{exc}") from exc

    # ---------------------------------------------------------------- 协议流程

    def hello(self, timeout: float | None = None) -> dict:
        """B2：发 HELLO，等待 HELLO_ACK 并校验 protocol_version。"""
        limit = self.config.hello_timeout if timeout is None else timeout
        self.send({"type": "HELLO"})
        deadline = _deadline(limit)
        while True:
            try:
                msg = self.read_message(timeout=max(0.0, deadline - _now()))
            except TimeoutError as exc:
                self._faulted = True
                raise HandshakeError(f"{limit} 秒内未收到 HELLO_ACK（引擎未启动）") from exc
            if msg.get("type") == "engine_error":
                self._faulted = True
                raise EngineExitedError(msg.get("msg", "引擎错误"))
            if msg.get("type") != "HELLO_ACK":
                continue  # 容错：忽略握手期间到达的其他事件
            version = msg.get("protocol_version")
            if version != PROTOCOL_VERSION:
                self._faulted = True
                raise HandshakeError(
                    f"协议版本不匹配：引擎 {version}，桥接层 {PROTOCOL_VERSION}"
                )
            return msg

    def start_game(self, level_id: int = 1, timeout: float | None = None) -> tuple[dict, dict, dict]:
        """B9：发 start，按序收 map / config / 首帧 state。"""
        limit = self.config.start_timeout if timeout is None else timeout
        self.send({"type": "start", "level_id": int(level_id)})
        deadline = _deadline(limit)
        received: dict[str, dict] = {}
        while len(received) < 3:
            try:
                msg = self.read_message(timeout=max(0.0, deadline - _now()))
            except TimeoutError as exc:
                self._faulted = True
                raise BridgeError(f"{limit} 秒内未收齐 map/config/首帧 state") from exc
            if msg.get("type") == "engine_error":
                self._faulted = True
                raise EngineExitedError(msg.get("msg", "引擎错误"))
            if msg.get("type") in ("map", "config", "state"):
                received.setdefault(msg["type"], msg)
        return received["map"], received["config"], received["state"]

    def restart_game(self, level_id: int = 1, timeout: float | None = None) -> tuple[dict, dict, dict]:
        """U7 / B9：复用同一进程重开一局。"""
        return self.start_game(level_id, timeout)

    # 指令快捷方法（与 PROTOCOL §3 一一对应）

    def place_tower(self, tower_type: str, cell: tuple[int, int]) -> None:
        self.send({"type": "place_tower", "tower_type": tower_type, "cell": [int(cell[0]), int(cell[1])]})

    def upgrade_tower(self, tower_id: int) -> None:
        self.send({"type": "upgrade_tower", "tower_id": int(tower_id)})

    def sell_tower(self, tower_id: int) -> None:
        self.send({"type": "sell_tower", "tower_id": int(tower_id)})

    def next_wave(self, wave_index: int) -> None:
        self.send({"type": "next_wave", "wave_index": int(wave_index)})

    def set_speed(self, value: int) -> None:
        self.send({"type": "set_speed", "value": int(value)})

    def pause(self) -> None:
        self.send({"type": "pause"})

    def resume(self) -> None:
        self.send({"type": "resume"})

    def toggle_focus(self, target_kind: str, target_id: int) -> None:
        self.send({"type": "toggle_focus", "target_kind": target_kind, "target_id": int(target_id)})

    # ---------------------------------------------------------------- 退出

    def _terminate_now(self) -> None:
        proc = self.process
        if proc is None or proc.poll() is not None:
            return
        try:
            proc.terminate()
        except OSError:
            pass
        try:
            proc.wait(timeout=self.config.kill_grace)
        except subprocess.TimeoutExpired:
            try:
                proc.kill()
                proc.wait(timeout=2)
            except OSError:
                pass

    def close(self) -> int:
        """B6 / B7：exit → BYE → terminate() → 1 秒 → kill()。返回退出码。"""
        if self._closed:
            return self.process.returncode if self.process else 0
        self._closed = True
        proc = self.process
        if proc is None:
            self._close_logs()
            return 0

        received_bye = False
        if proc.poll() is None:
            try:
                self.send({"type": "exit"})
            except (EngineExitedError, ValueError):
                pass
            deadline = _deadline(self.config.bye_timeout)
            while True:
                remaining = deadline - _now()
                if remaining <= 0:
                    break
                try:
                    msg = self.read_message(timeout=remaining)
                except (TimeoutError, EngineExitedError, ProtocolError):
                    break
                if msg.get("type") == "BYE":
                    received_bye = True
                    break

        try:
            code = proc.wait(timeout=max(0.1, self.config.bye_timeout / 2))
        except subprocess.TimeoutExpired:
            self._terminate_now()
            code = proc.returncode if proc.returncode is not None else -1

        for thread in (self._stdout_thread, self._stderr_thread):
            if thread is not None:
                thread.join(timeout=1.0)
        for pipe in (proc.stdin, proc.stdout, proc.stderr):
            if pipe is not None:
                try:
                    pipe.close()
                except OSError:
                    pass
        self._close_logs()

        if not received_bye and code == 0:
            # stdin EOF 路径允许没有 BYE，但退出码必须为 0（B6）
            pass
        elif code != 0 and not self._faulted:
            raise EngineExitedError(f"引擎关闭异常，退出码 {code}", code)
        return code

    def __enter__(self) -> "BridgeSession":
        return self.start_process()

    def __exit__(self, exc_type, exc, tb) -> None:
        try:
            self.close()
        except EngineExitedError:
            if exc_type is None:
                raise


def _now() -> float:
    import time
    return time.monotonic()


def _deadline(seconds: float) -> float:
    return _now() + seconds
