"""模拟引擎入口（TEAM_INTERFACE C3）。

与界面组交付的 ``ui/CarrotTD/src/contract_mock.py`` 同源：直接运行该脚本，
保证 Qt 侧与 Python 桥接侧拿到完全一致的假数据，不维护第二份实现。

用法：
    python -m bridge.mock_engine
    python -m bridge.cli --mock --demo
"""

from __future__ import annotations

import runpy
import sys
from pathlib import Path

SCRIPT = Path(__file__).resolve().parents[1] / "ui" / "CarrotTD" / "src" / "contract_mock.py"


def main() -> None:
    if not SCRIPT.is_file():
        raise SystemExit(f"找不到模拟引擎脚本：{SCRIPT}")
    sys.argv[0] = str(SCRIPT)
    runpy.run_path(str(SCRIPT), run_name="__main__")


if __name__ == "__main__":
    main()
