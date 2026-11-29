"""路径折线与行驶距离（L1 战斗线负责，见 CONTRACT D2 / §2）。

唯一坐标出口：屏幕/世界坐标只能由 ``pos_at(s)`` 得到，别处不得自行插值。
"""

from __future__ import annotations

import bisect


class Path:
    length: float

    def __init__(self, points) -> None:
        pts = [(float(x), float(y)) for x, y in points]
        if not pts:
            raise ValueError("路径至少需要一个点")

        self.points = pts
        # seg_lengths[i]：points[i] → points[i+1] 的长度；cum[i]：第 i 段起点的累计距离
        self.seg_lengths: list[float] = []
        self.cum: list[float] = [0.0]
        for (x1, y1), (x2, y2) in zip(pts, pts[1:]):
            # 相邻点同行或同列（配置校验已保证），段长即曼哈顿距离
            seg = abs(x2 - x1) + abs(y2 - y1)
            self.seg_lengths.append(seg)
            self.cum.append(self.cum[-1] + seg)
        self.length = self.cum[-1]

    def pos_at(self, s: float) -> tuple[float, float]:
        """返回已行驶距离 s 处的**格子中心坐标**（浮点），s 先按 [0, length] 夹取。

        K1：格子中心 = 格索引 + 0.5，所以首点 (0, 4) 处 pos_at(0) == (0.5, 4.5)。
        引擎不做像素换算，界面侧统一 pixel = origin + coord * cell_size。
        """
        s = self.clamp(s)
        # 端点单独返回，既避开 length == 0 的除零，也避免浮点累积误差
        if s >= self.length:
            x, y = self.points[-1]
            return (x + 0.5, y + 0.5)
        if s <= 0.0:
            x, y = self.points[0]
            return (x + 0.5, y + 0.5)

        index = bisect.bisect_right(self.cum, s) - 1
        x1, y1 = self.points[index]
        x2, y2 = self.points[index + 1]
        seg = self.seg_lengths[index]
        if seg <= 0.0:  # 重合点（配置校验会拦），原地不动
            return (x1 + 0.5, y1 + 0.5)

        t = s - self.cum[index]
        dx, dy = x2 - x1, y2 - y1
        if dy == 0.0:
            x, y = x1 + (t if dx > 0.0 else -t), y1
        elif dx == 0.0:
            x, y = x1, y1 + (t if dy > 0.0 else -t)
        else:  # 配置校验保证不出现斜线，这里仅作兜底
            x, y = x1 + dx * (t / seg), y1 + dy * (t / seg)
        return (x + 0.5, y + 0.5)

    def clamp(self, s: float) -> float:
        return max(0.0, min(float(s), self.length))
