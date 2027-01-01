from collections.abc import Sequence
from typing import Protocol

class RandomSource[T](Protocol):
    def randrange(self, stop: int) -> int: ...

    def choices(self, population: Sequence[T], weights: Sequence[float] | None = None) -> list[T]: ...
