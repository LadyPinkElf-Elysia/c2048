#ifndef GAME_H
#define GAME_H

#include "types.h"
#include "matrix.h"
#include "history.h"
#include "matrix_state.h"
#include "tile.h"
#include "logic.h"

/**
 * @file game.h
 * @brief 面向使用者的 2048 组合功能接口。
 */

/**
 * @brief 一局游戏共享的上下文。
 * @note matrix 和 history 都由 game_create 创建，并由 game_destroy 统一释放。
 *       score 是当前棋盘对应的累计总分，会在移动、撤销和重做时同步维护。
 */
typedef struct {
	Matrix* matrix;       /**< 当前棋盘对象。 */
	History* history;     /**< 当前历史对象，拥有保存快照的链表。 */
	ScoreType score;      /**< 当前累计总分。 */
} GameContext;

GameContext* game_create(PositionValueType rows, PositionValueType cols, size_t capacity);
void game_destroy(GameContext* game);

ScoreType game_get_score(const GameContext* game);

CellValue game_get_cell_value(const GameContext* game,PositionValueType r,PositionValueType c);
void game_set_cell_value(GameContext* game,PositionValueType r,PositionValueType c,CellValue value);

size_t game_get_empty_count(const GameContext* game);

bool game_move(GameContext* game, Direction dir);

bool game_reload(GameContext* game);
bool game_record(GameContext* game, bool* rollback_ok);

bool game_place_tile(GameContext* game, size_t idx, Tile value, bool* rollback_ok);

bool game_undo(GameContext* game);
bool game_redo(GameContext* game);

#endif //GAME_H
