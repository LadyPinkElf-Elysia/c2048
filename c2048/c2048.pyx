# cython: language_level=3

import math

from libc.stddef cimport size_t


cdef int value_to_exponent(value) except -1:
    cdef int exponent

    if not isinstance(value, int):
        raise TypeError("格子值必须是整数")
    if value < 2:
        raise ValueError("格子值必须是大于等于 2 的 2 的幂")

    exponent = int(math.log2(value))
    if (exponent > 255 or value != 2 ** exponent):
        raise ValueError("格子值必须是大于等于 2 的 2 的幂")

    return exponent


cdef class Game:
    """GameContext* 的 Python 对象包装，方法一一对应 C API。"""

    cdef GameContext* _ctx
    cdef readonly PositionValueType rows
    cdef readonly PositionValueType cols

    def __cinit__(self, int rows=4, int cols=4, size_t capacity=20)->None:
        if not (1 <= rows <= MAX_ROWS):
            raise ValueError(f"行数必须在 1 到 {MAX_ROWS} 之间")
        if not (1 <= cols <= MAX_COLS):
            raise ValueError(f"列数必须在 1 到 {MAX_COLS} 之间")

        self._ctx = game_create(<PositionValueType>rows, <PositionValueType>cols, capacity)
        if not self._ctx:
            raise MemoryError("游戏创建失败")
            
        self.rows = <PositionValueType>rows
        self.cols = <PositionValueType>cols

    def __dealloc__(self)->None:
        if self._ctx:
            game_destroy(self._ctx)

    cdef inline GameContext* _get_ctx(self) except NULL:
        if not self._ctx:
            raise RuntimeError("游戏已经关闭")
        return self._ctx

    def close(self)->None:
        """释放 C 侧 GameContext，可重复调用。"""
        if self._ctx:
            game_destroy(self._ctx)
            self._ctx = NULL

    def __enter__(self) -> Game:
        return self

    def __exit__(self, exc_type, exc_value, traceback) -> None:
        self.close()

    @property
    def score(self)->int:
        return <int>game_get_score(self._get_ctx())

    @property
    def empty_count(self) -> int:
        return <int>game_get_empty_count(self._get_ctx())

    def __getitem__(self, tuple[int, int] key) -> int:
        cdef int r
        cdef int c

        r, c = key
        return Cell(self, r, c).value

    def __setitem__(self, tuple[int, int] key, value) -> None:
        cdef int r
        cdef int c

        r, c = key
        Cell(self, r, c).value = value

    def move(self, Direction direction) -> bool:
        """执行一次移动；方向参数使用 Direction。"""
        return bool(game_move(self._get_ctx(), direction))

    def reload(self) -> bool:
        """把历史 current 指向的快照恢复到棋盘并同步分数。"""
        return bool(game_reload(self._get_ctx()))

    def record(self) -> GameTransactionResult:
        """保存当前棋盘和累计总分，返回 GameTransactionResult。"""
        return game_record(self._get_ctx())

    def place_tile(self, size_t idx, value) -> GameTransactionResult:
        """在第 idx 个空格放入实际数字；值必须对应当前有效的 Tile 枚举值。"""
        cdef int exponent = value_to_exponent(value)
        try:
            Tile(exponent)
        except ValueError:
            raise ValueError("新数字不是有效的 Tile 枚举值")
        return game_place_tile(self._get_ctx(), idx, <Tile>exponent)

    def undo(self) -> bool:
        return bool(game_undo(self._get_ctx()))

    def redo(self) -> bool:
        return bool(game_redo(self._get_ctx()))


class Cell:
    def __init__(self, Game game, int r, int c) -> None:
        if not (0 <= r < game.rows and 0 <= c < game.cols):
            raise IndexError("格子位置超出范围")

        self.game = game
        self.r = r
        self.c = c

    @property
    def value(self) -> int:
        cdef Game game = <Game>self.game
        cdef int r = self.r
        cdef int c = self.c

        exponent = game_get_cell_value(game._get_ctx(), <PositionValueType>r, <PositionValueType>c)
        if exponent == 0:
            return 0
        return 2 ** exponent

    @value.setter
    def value(self, value) -> None:
        cdef Game game = <Game>self.game
        cdef int r = self.r
        cdef int c = self.c
        cdef int exponent

        if value == 0:
            exponent = 0
        else:
            exponent = value_to_exponent(value)

        game_set_cell_value(game._get_ctx(), <PositionValueType>r, <PositionValueType>c, <CellValue>exponent)


__all__ = [
    "Direction",
    "Tile",
    "GameTransactionResult",
    "Game",
]
