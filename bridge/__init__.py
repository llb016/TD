"""搭桥层：Qt 界面与引擎之间的 Python 侧参考实现（PROTOCOL v1）。

与 ``ui/CarrotTD/src/contract_session.h`` 行为对齐：
握手校验、stdout/stderr 分离、64KB 行上限、超时兜底、日志落盘、异常重开。
"""

from .session import (
    BridgeConfig,
    BridgeError,
    BridgeSession,
    EngineExitedError,
    HandshakeError,
    ProtocolError,
)

__all__ = [
    "BridgeConfig",
    "BridgeError",
    "BridgeSession",
    "EngineExitedError",
    "HandshakeError",
    "ProtocolError",
]
