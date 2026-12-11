"""格子坐标与占格（L1 战斗线负责，见 CONTRACT D7 / §2）。

语义（实现时必须满足）：
- in_bounds(cell): 0 <= x < width 且 0 <= y < height
- is_buildable(cell): 在界内、不在路径格、不在 blocked、未被占用
- occupy/release/occupant: 维护 cell -> entity_id 的唯一占用关系
"""

from __future__ import annotations


def _as_cell(cell):
    """归一化成 (int, int)；形状不对返回 None（调用方按"越界"处理）。"""
    try:
        x, y = cell
        return (int(x), int(y))
    except (TypeError, ValueError):
        return None


def _rasterize(points) -> set:
    """把折线**顶点列表**展开成路面格子集合（含每个顶点本身）。

    World 传给 Grid 的是 map.json 里的顶点（见 world.py），只收顶点会漏掉整条马路，
    因此这里逐格补全；相邻顶点本来就合法（同行/同列），对角线仅作兜底（先横后竖）。
    """
    cells: set = set()
    pts = [(int(x), int(y)) for x, y in points]
    if not pts:
        return cells

    cells.add(pts[0])
    for (x1, y1), (x2, y2) in zip(pts, pts[1:]):
        x, y = x1, y1
        step = 1 if x2 > x1 else -1
        while x != x2:
            x += step
            cells.add((x, y))
        step = 1 if y2 > y1 else -1
        while y != y2:
            y += step
            cells.add((x, y))
    return cells


class Grid:
    width: int
    height: int
    path_cells: set
    blocked: set
    occupied: dict

    def __init__(self, width: int, height: int, path_cells=(), blocked=(), *, path_sections=()) -> None:
        self.width = int(width)
        self.height = int(height)
        self.path_cells = _rasterize(path_cells)
        for section in path_sections:
            self.path_cells.update(_rasterize(section))
        self.blocked = {(int(x), int(y)) for x, y in blocked}
        self.occupied: dict[tuple[int, int], int] = {}
        self._forbidden = self.path_cells | self.blocked

    def in_bounds(self, cell) -> bool:
        point = _as_cell(cell)
        if point is None:
            return False
        x, y = point
        return 0 <= x < self.width and 0 <= y < self.height

    def is_path(self, cell) -> bool:
        point = _as_cell(cell)
        return point is not None and point in self.path_cells

    def is_blocked(self, cell) -> bool:
        point = _as_cell(cell)
        return point is not None and point in self.blocked

    def is_buildable(self, cell) -> bool:
        point = _as_cell(cell)
        if point is None or not self.in_bounds(point):
            return False
        return point not in self._forbidden and point not in self.occupied

    def occupy(self, cell, entity_id: int) -> None:
        point = _as_cell(cell)
        if point is None:
            raise ValueError(f"格子坐标非法：{cell!r}")
        if point in self.occupied:
            raise ValueError(f"格子已被占用：{point}（占用者 {self.occupied[point]}）")
        self.occupied[point] = int(entity_id)

    def release(self, cell) -> None:
        point = _as_cell(cell)
        if point is None:
            return
        self.occupied.pop(point, None)

    def occupant(self, cell):
        point = _as_cell(cell)
        if point is None:
            return None
        return self.occupied.get(point)
