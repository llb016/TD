"""L1 · Path：折线长度表与格心坐标（CONTRACT D2 / K1）。"""

from __future__ import annotations

import sys
import unittest
from pathlib import Path as _FsPath

ROOT = _FsPath(__file__).resolve().parents[1]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

from engine.core.path import Path  # noqa: E402


class TestPathLength(unittest.TestCase):
    def test_straight_segment(self) -> None:
        self.assertEqual(Path([[0, 4], [6, 4]]).length, 6.0)

    def test_polyline_sums_segments(self) -> None:
        self.assertEqual(Path([[0, 4], [6, 4], [6, 8]]).length, 10.0)

    def test_single_point_has_zero_length(self) -> None:
        self.assertEqual(Path([[3, 2]]).length, 0.0)

    def test_segment_lengths_and_cumulative_table(self) -> None:
        path = Path([[0, 4], [6, 4], [6, 8]])
        self.assertEqual(path.seg_lengths, [6.0, 4.0])
        self.assertEqual(path.cum, [0.0, 6.0, 10.0])


class TestPosAt(unittest.TestCase):
    def test_positions_are_cell_centers(self) -> None:
        path = Path([[0, 4], [6, 4]])
        self.assertEqual(path.pos_at(0), (0.5, 4.5))
        self.assertEqual(path.pos_at(3), (3.5, 4.5))
        self.assertEqual(path.pos_at(6), (6.5, 4.5))

    def test_clamps_below_and_above(self) -> None:
        path = Path([[0, 4], [6, 4]])
        self.assertEqual(path.pos_at(-1), path.pos_at(0))
        self.assertEqual(path.pos_at(99), path.pos_at(path.length))
        self.assertEqual(path.pos_at(99), (6.5, 4.5))

    def test_turn_follows_next_segment(self) -> None:
        path = Path([[0, 4], [6, 4], [6, 8]])
        self.assertEqual(path.pos_at(7), (6.5, 5.5))

    def test_reversed_direction(self) -> None:
        path = Path([[6, 4], [0, 4]])
        self.assertEqual(path.pos_at(0), (6.5, 4.5))
        self.assertEqual(path.pos_at(3), (3.5, 4.5))
        self.assertEqual(path.pos_at(6), (0.5, 4.5))

    def test_no_jump_across_segment_boundary(self) -> None:
        path = Path([[0, 4], [6, 4], [6, 8]])
        before = path.pos_at(6 - 1e-9)
        after = path.pos_at(6 + 1e-9)
        self.assertLess(abs(before[0] - after[0]), 1e-6)
        self.assertLess(abs(before[1] - after[1]), 1e-6)

    def test_single_point_path_never_divides_by_zero(self) -> None:
        path = Path([[3, 2]])
        self.assertEqual(path.pos_at(0), (3.5, 2.5))
        self.assertEqual(path.pos_at(5), (3.5, 2.5))


class TestClamp(unittest.TestCase):
    def test_clamp_bounds(self) -> None:
        path = Path([[0, 4], [6, 4]])
        self.assertEqual(path.clamp(-3), 0.0)
        self.assertEqual(path.clamp(2.5), 2.5)
        self.assertEqual(path.clamp(99), 6.0)
        self.assertEqual(path.clamp(3), 3.0)

    def test_empty_points_rejected(self) -> None:
        with self.assertRaises(ValueError):
            Path([])


if __name__ == "__main__":
    unittest.main()
