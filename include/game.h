#ifndef GAME_H
#define GAME_H

#include "types.h"
#include "matrix.h"
#include "tile.h"
#include "logic.h"

/**
 * @file game.h
 * @brief 面向使用者的 2048 组合功能接口。
 */

typedef struct GameModuleHistory GameModuleHistory;

/**
 * @brief 游戏的模块配置。
 * @note history 为 NULL 表示不加载历史模块，此时保存、撤销和重做不可用。
 *       Game 只借用配置指针，配置和模块必须比 GameContext 活得更久。
 */
typedef struct GameConfig {
	const GameModuleHistory* history; /**< 历史模块指针；NULL 表示不启用历史。 */
} GameConfig;

/**
 * @brief 一局游戏共享的上下文。
 * @note matrix 由 game_create 创建并由 game_destroy 释放；
 *       config 及其中的模块由调用方管理，Game 不负责销毁。
 */
typedef struct {
	Matrix* matrix;       /**< 当前棋盘对象。 */
	ScoreType score;      /**< 当前累计总分。 */
	const GameConfig* config; /**< 可选的模块配置指针，可以为 NULL。 */
} GameContext;

GameContext* game_create(PositionValueType rows,PositionValueType cols,const GameConfig* config);
void game_destroy(GameContext* game);

ScoreType game_get_score(const GameContext* game);

CellValue game_get_cell_value(const GameContext* game, PositionValueType r, PositionValueType c);
void game_set_cell_value(GameContext* game, PositionValueType r, PositionValueType c, CellValue value);

size_t game_get_empty_count(const GameContext* game);

bool game_move(GameContext* game, Direction dir);

bool game_reload(GameContext* game);
bool game_record(GameContext* game, bool* rollback_ok);

bool game_place_tile(GameContext* game, size_t idx, Tile value, bool* rollback_ok);

bool game_undo(GameContext* game);
bool game_redo(GameContext* game);

#endif //GAME_H
