# cython: language_level=3

from libc.stddef cimport size_t
from libc.stdint cimport int8_t, uint8_t, uint32_t


cdef extern from "../native/api/game.h" nogil:
    ctypedef int8_t PositionIndexType
    ctypedef uint8_t PositionValueType
    ctypedef uint8_t CellValue
    ctypedef uint32_t ScoreType

    cpdef enum Direction:
        UP
        DOWN
        LEFT
        RIGHT

    cpdef enum Tile:
        TILE_2 = 1
        TILE_4 = 2

    cpdef enum GameTransactionResult:
        GAME_TRANSACTION_SUCCESS
        GAME_TRANSACTION_FAILED_ROLLED_BACK
        GAME_TRANSACTION_FAILED_ROLLBACK_FAILED

    ctypedef struct GameContext:
        pass

    GameContext* game_create(PositionValueType rows, PositionValueType cols, size_t capacity) except NULL
    void game_destroy(GameContext* game)

    ScoreType game_get_score(const GameContext* game)

    CellValue game_get_cell_value(const GameContext* game, PositionValueType r, PositionValueType c)
    void game_set_cell_value(GameContext* game, PositionValueType r, PositionValueType c, CellValue value)

    size_t game_get_empty_count(const GameContext* game)

    bint game_move(GameContext* game, Direction direction)

    bint game_reload(GameContext* game)
    GameTransactionResult game_record(GameContext* game)

    GameTransactionResult game_place_tile(GameContext* game, size_t idx, Tile value)
    
    bint game_undo(GameContext* game)
    bint game_redo(GameContext* game)


cdef extern from "../native/api/constants.h" nogil:
    const PositionValueType MAX_ROWS
    const PositionValueType MAX_COLS
