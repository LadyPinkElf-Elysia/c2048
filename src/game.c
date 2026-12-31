#include "../include/game.h"
#include "../include/game_module_history.h"

/**
 * @file game.c
 * @brief game 核心实现：棋盘、移动、落子以及通过配置调用的可选历史模块。
 */

/**
 * @brief 从游戏配置中取得历史模块。
 * @param game 游戏上下文。
 * @return 已配置的历史模块指针；未配置时返回 NULL。
 */
static const GameModuleHistory* game_get_history_module(const GameContext* game) {
	if (game->config == NULL) {
		return NULL;
	}

	return game->config->history;
}

/**
 * @brief 创建空棋盘和游戏上下文。
 * @param rows 棋盘行数，调用者必须保证合法。
 * @param cols 棋盘列数，调用者必须保证合法。
 * @param config 可选的模块配置指针；可以为 NULL。调用者保证其生命周期覆盖 Game。
 * @return 成功返回新的 GameContext；分配失败返回 NULL。
 * @note 创建后 score 为 0、棋盘全空。本函数不创建历史模块；
 *       历史功能由调用方通过 game_module_history_create 创建并放入 GameConfig。
 */
GameContext* game_create(PositionValueType rows,PositionValueType cols,const GameConfig* config) {
	GameContext* game = (GameContext*)malloc(sizeof(GameContext));
	if (game == NULL) {
		return NULL;
	}

	Matrix* matrix = matrix_create(rows, cols, NULL);
	if (matrix == NULL) {
		free(game);
		return NULL;
	}

	game->matrix = matrix;
	game->score = 0;
	game->config = config;
	return game;
}

/**
 * @brief 释放棋盘和游戏上下文。
 * @param game 有效游戏上下文，必须非空。
 * @note Game 只借用配置指针，不释放 GameConfig 或其中的模块；
 *       历史模块应由调用方使用 game_module_history_destroy 单独释放。
 */
void game_destroy(GameContext* game) {
	matrix_destroy(game->matrix);
	free(game);
}

/**
 * @brief 读取当前累计总分。
 * @param game 游戏上下文。
 * @return game->score。
 */
ScoreType game_get_score(const GameContext* game) {
	return game->score;
}

/**
 * @brief 读取指定格子的幂次值。
 * @param game 游戏上下文。
 * @param r 行号，调用者必须保证合法。
 * @param c 列号，调用者必须保证合法。
 * @return 该位置的 CellValue。
 */
CellValue game_get_cell_value(const GameContext* game,PositionValueType r,PositionValueType c) {
	return matrix_get_cell(game->matrix, r, c);
}

/**
 * @brief 直接写入指定格子的幂次值。
 * @param game 游戏上下文。
 * @param r 行号，调用者必须保证合法。
 * @param c 列号，调用者必须保证合法。
 * @param value 要写入的幂次值。
 * @note 不修改历史、总分；需要保存时由调用方调用 game_record。
 */
void game_set_cell_value(GameContext* game,PositionValueType r,PositionValueType c,CellValue value) {
	matrix_set_cell(game->matrix, r, c, value);
}

/**
 * @brief 查询当前棋盘的空格数量。
 * @param game 游戏上下文。
 * @return 空格总数。
 */
size_t game_get_empty_count(const GameContext* game) {
	return get_empty_count(game->matrix);
}

/**
 * @brief 按方向移动棋盘，成功时累加本次移动得分。
 * @param game 游戏上下文。
 * @param dir 合法移动方向。
 * @return 发生移动或合并返回 true；无变化返回 false 且总分不变。
 * @note 不生成新数字，也不保存历史；调用方成功后再决定新数字并调用 game_place_tile。
 */
bool game_move(GameContext* game, Direction dir) {
	MoveResult result = move_logic(game->matrix, dir);

	if (!result.moved) {
		return false;
	}

	game->score += result.score;
	return true;
}

/**
 * @brief 通过已加载的历史模块恢复 current 快照的棋盘和累计总分。
 * @param game 游戏上下文。
 * @return 配置了历史模块且存在可恢复快照时返回 true；否则返回 false。
 * @note 不移动历史游标，不修改历史节点。
 *       未配置历史模块时，棋盘和总分保持不变。
 */
bool game_reload(GameContext* game) {
	const GameModuleHistory* module = game_get_history_module(game);
	if (module == NULL || module->reload == NULL) {
		return false;
	}

	return module->reload(module->ctx, game->matrix, &game->score);
}

/**
 * @brief 保存当前棋盘和累计总分；保存失败时尝试回滚。
 * @param game 游戏上下文。
 * @param rollback_ok 输出参数，调用者必须提供有效指针。
 * @return 保存成功返回 true；未加载历史模块或保存失败返回 false。
 * @note 返回 true 时 *rollback_ok 为 false。
 *       保存失败时调用 game_reload，*rollback_ok 表示回滚是否成功。
 *       未配置历史模块时返回 false，且 *rollback_ok 为 false。
 */
bool game_record(GameContext* game, bool* rollback_ok) {
	const GameModuleHistory* module = game_get_history_module(game);

	if (module == NULL || module->record == NULL) {
		*rollback_ok = false;
		return false;
	}

	if (module->record(module->ctx, game->matrix, game->score)) {
		*rollback_ok = false;
		return true;
	}

	*rollback_ok = game_reload(game);
	return false;
}

/**
 * @brief 按调用方提供的空格序号和数字落子；失败时尝试回滚。
 * @param game 游戏上下文。
 * @param idx 第几个空格，从 0 开始，按行优先计数。
 * @param value 要放入的数字。
 * @param rollback_ok 输出参数，调用者必须提供有效指针。
 * @return 落子成功返回 true；失败返回 false。
 * @note 成功时只修改棋盘，不保存快照，也不修改累计总分。
 *       失败时调用 game_reload，*rollback_ok 表示回滚是否成功；
 *       未配置历史模块或没有当前快照时无法回滚，*rollback_ok 为 false。
 */
bool game_place_tile(GameContext* game,size_t idx,Tile value,bool* rollback_ok) {
	if (gen_tile(game->matrix, idx, value)) {
		*rollback_ok = false;
		return true;
	}

	*rollback_ok = game_reload(game);
	return false;
}

/**
 * @brief 通过历史模块撤销到前一个快照，并同步棋盘和累计总分。
 * @param game 游戏上下文。
 * @return 存在可撤销快照并恢复成功返回 true；否则返回 false。
 * @note 未配置历史模块或模块不支持撤销时返回 false。
 */
bool game_undo(GameContext* game) {
	const GameModuleHistory* module = game_get_history_module(game);
	if (module == NULL || module->undo == NULL) {
		return false;
	}

	return module->undo(module->ctx, game->matrix, &game->score);
}

/**
 * @brief 通过历史模块重做到后一个快照，并同步棋盘和累计总分。
 * @param game 游戏上下文。
 * @return 存在可重做快照并恢复成功返回 true；否则返回 false。
 * @note 未配置历史模块或模块不支持重做时返回 false。
 */
bool game_redo(GameContext* game) {
	const GameModuleHistory* module = game_get_history_module(game);
	if (module == NULL || module->redo == NULL) {
		return false;
	}

	return module->redo(module->ctx, game->matrix, &game->score);
}
