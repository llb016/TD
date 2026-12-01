"""L1 · Grid：折线栅格化 + 可建判定 + 占格表（CONTRACT D7 / §2）。"""

from __future__ import annotations

import sys
import unittest
from pathlib import Path as _FsPath

ROOT = _FsPath(__file__).resolve().parents[1]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

from engine.core.grid import Grid  # noqa: E402
from engine.core.path import Path  # noqa: E402


class TestRasterize(unittest.TestCase):
    def test_vertices_expand_to_whole_road(self) -> None:
        grid = Grid(16, 10, path_cells=[[0, 4], [6, 4]])
        self.assertIn((3, 4), grid.path_cells)
        self.assertIn((0, 4), grid.path_cells)
        self.assertIn((6, 4), grid.path_cells)
        self.assertFalse(grid.is_buildable((3, 4)))

    def test_turn_corner_is_road(self) -> None:
        grid = Grid(16, 10, path_cells=[[0, 4], [6, 4], [6, 8]])
        for cell in ((6, 4), (6, 5), (6, 8), (4, 4)):
            self.assertIn(cell, grid.path_cells, cell)
        self.assertTrue(grid.is_buildable((3, 3)))

    def test_reversed_segment_covers_same_cells(self) -> None:
        forward = Grid(16, 10, path_cells=[[0, 4], [6, 4]]).path_cells
        backward = Grid(16, 10, path_cells=[[6, 4], [0, 4]]).path_cells
        self.assertEqual(forward, backward)

    def test_blocked_cells_are_not_buildable(self) -> None:
        grid = Grid(16, 10, blocked=[[2, 2]])
        self.assertFalse(grid.is_buildable((2, 2)))
        self.assertTrue(grid.is_buildable((2, 3)))

    def test_list_cell_accepted(self) -> None:
        grid = Grid(16, 10, path_cells=[[0, 4], [6, 4]])
        self.assertFalse(grid.is_buildable([3, 4]))
        self.assertTrue(grid.is_buildable([3, 3]))


class TestBounds(unittest.TestCase):
    def test_in_bounds_edges(self) -> None:
        grid = Grid(16, 10)
        self.assertTrue(grid.in_bounds((0, 0)))
        self.assertTrue(grid.in_bounds((15, 9)))
        self.assertFalse(grid.in_bounds((16, 0)))
        self.assertFalse(grid.in_bounds((-1, 0)))
        self.assertFalse(grid.in_bounds((0, 10)))

    def test_out_of_bounds_not_buildable(self) -> None:
        grid = Grid(16, 10)
        self.assertFalse(grid.is_buildable((16, 0)))
        self.assertFalse(grid.is_buildable((-1, 0)))

    def test_malformed_cell_not_buildable(self) -> None:
        grid = Grid(16, 10)
        self.assertFalse(grid.in_bounds(None))
        self.assertFalse(grid.is_buildable("nope"))


class TestOccupancy(unittest.TestCase):
    def setUp(self) -> None:
        self.grid = Grid(16, 10, path_cells=[[0, 4], [6, 4]])

    def test_occupy_blocks_and_records_occupant(self) -> None:
        self.grid.occupy((3, 3), 7)
        self.assertFalse(self.grid.is_buildable((3, 3)))
        self.assertEqual(self.grid.occupant((3, 3)), 7)

    def test_release_restores_buildable(self) -> None:
        self.grid.occupy((3, 3), 7)
        self.grid.release((3, 3))
        self.assertIsNone(self.grid.occupant((3, 3)))
        self.assertTrue(self.grid.is_buildable((3, 3)))

    def test_double_occupy_raises(self) -> None:
        self.grid.occupy((3, 3), 7)
        with self.assertRaises(ValueError):
            self.grid.occupy((3, 3), 8)

    def test_release_unoccupied_is_silent(self) -> None:
        self.grid.release((5, 5))
        self.assertIsNone(self.grid.occupant((5, 5)))

    def test_occupant_of_empty_cell_is_none(self) -> None:
        self.assertIsNone(self.grid.occupant((9, 9)))


class TestPathGridConsistency(unittest.TestCase):
    """折线上任意一点所在格子必须是路面格。

    这是"HANDOFF §7 · 能在马路上建塔"的直接回归守卫：Grid 只收顶点时会在这里失败。
    """

    ROAD = [[0, 4], [6, 4], [6, 8], [12, 8], [12, 2], [15, 2]]  # 与 map.json 同形状

    def assert_road_is_covered(self, points, width=16, height=10) -> None:
        path = Path(points)
        grid = Grid(width, height, path_cells=points)
        steps = max(1, int(round(path.length / 0.01)))
        for index in range(steps + 1):
            s = path.length * index / steps
            x, y = path.pos_at(s)
            cell = (int(x), int(y))
            self.assertIn(cell, grid.path_cells, f"s={s:.3f} → {cell}")
            self.assertFalse(grid.is_buildable(cell), f"s={s:.3f} → {cell}")

    def test_polyline_with_four_turns(self) -> None:
        self.assert_road_is_covered(self.ROAD)

    def test_vertical_segment_downwards(self) -> None:
        self.assert_road_is_covered([[3, 9], [3, 0]])

    def test_reverse_horizontal_segment(self) -> None:
        self.assert_road_is_covered([[9, 3], [0, 3]])

    def test_single_cell_road(self) -> None:
        grid = Grid(16, 10, path_cells=[[5, 5]])
        self.assertEqual(grid.path_cells, {(5, 5)})
        self.assertFalse(grid.is_buildable((5, 5)))


if __name__ == "__main__":
    unittest.main()
