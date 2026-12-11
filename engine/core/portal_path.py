"""A route made of ordinary paths separated by instantaneous portal jumps."""

from bisect import bisect_right
from itertools import accumulate

from .path import Path


class PortalPath:
    """Keep the engine's distance and grid-center coordinate conventions."""

    def __init__(self, legs) -> None:
        self.legs = tuple(Path(leg) for leg in legs)
        if not self.legs or any(leg.length <= 0 for leg in self.legs):
            raise ValueError("每段传送路线必须包含可行走的距离")
        self.ends = tuple(accumulate(leg.length for leg in self.legs))
        self.length = self.ends[-1]

    def clamp(self, distance: float) -> float:
        return max(0.0, min(float(distance), self.length))

    def pos_at(self, distance: float) -> tuple[float, float]:
        distance = self.clamp(distance)
        if distance == self.length:
            return self.legs[-1].pos_at(self.legs[-1].length)
        # The entrance distance belongs to the exit leg. Any extra movement
        # in the same tick is applied from that exit.
        index = bisect_right(self.ends, distance)
        start = self.ends[index - 1] if index else 0.0
        return self.legs[index].pos_at(distance - start)
