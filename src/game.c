#include "../include/game.h"

/**
 * @file game.c
 * @brief game 层组合功能实现：资源管理、数据读写、移动、记录、回滚和撤销重做。
 */

/** @brief 链表节点数据释放适配函数，将 void* 转回 MatrixState* 后销毁。 */
static void destroy_state(void* data) {
	matrix_state_destroy((MatrixState*)data);
}

/**
 * @brief 创建空棋盘、空历史和游戏上下文。
 * @param rows 棋盘行数，调用者必须保证合法。
 * @param cols 棋盘列数，调用者必须保证合法。
 * @param capacity 历史容量上限，0 表示不限制。
 * @return 成功返回新的 GameContext，任一分配失败返回 NULL 并回滚已分配对象。
 * @note 创建后 score 为 0、棋盘全空、历史 current 指向哨兵，尚未保存初始快照。
 */
GameContext* game_create(PositionValueType rows,PositionValueType cols,size_t capacity) {
	GameContext* game=(GameContext*)malloc(sizeof(GameContext));
	if(game==NULL){
		return NULL;
	}

	Matrix* matrix=matrix_create(rows,cols,NULL);
	if(matrix==NULL){
		free(game);
		return NULL;
	}

	LinkedList* list=linked_list_create(destroy_state);
	if(list==NULL){
		matrix_destroy(matrix);
		free(game);
		return NULL;
	}

	History* history=history_create(list,capacity);
	if(history==NULL){
		linked_list_destroy(list);
		matrix_destroy(matrix);
		free(game);
		return NULL;
	}

	game->score=0;
	game->history=history;
	game->matrix=matrix;

	return game;
}

/**
 * @brief 释放游戏历史、棋盘和上下文本身。
 * @param game 有效游戏上下文，必须非空。
 * @note history_destroy 会一并释放链表对象及其全部快照。
 */
void game_destroy(GameContext* game){
	history_destroy(game->history);
	matrix_destroy(game->matrix);
	free(game);
}

/**
 * @brief 读取当前累计总分。
 * @param game 游戏上下文。
 * @return game->score。
 */
ScoreType game_get_score(const GameContext* game){
	return game->score;
}

/**
 * @brief 读取指定格子的幂次值。
 * @param game 游戏上下文。
 * @param r 行号，调用者必须保证合法。
 * @param c 列号，调用者必须保证合法。
 * @return 该位置的 CellValue。
 */
CellValue game_get_cell_value(const GameContext* game, PositionValueType r, PositionValueType c){
	return matrix_get_cell(game->matrix, r, c);
}

/**
 * @brief 直接写入指定格子的幂次值。
 * @param game 游戏上下文。
 * @param r 行号，调用者必须保证合法。
 * @param c 列号，调用者必须保证合法。
 * @param value 要写入的幂次值。
 * @note 不修改历史和总分，需要记录时由调用者调用 game_record。
 */
void game_set_cell_value(GameContext* game, PositionValueType r, PositionValueType c,CellValue value){
	matrix_set_cell(game->matrix, r, c, value);
}

/**
 * @brief 查询当前棋盘的空白格子数量。
 * @param game 游戏上下文。
 * @return 空格总数。
 */
size_t game_get_empty_count(const GameContext* game){
	return get_empty_count(game->matrix);
}

/**
 * @brief 按给定方向移动棋盘，成功时累加移动得分。
 * @param game 游戏上下文。
 * @param dir 合法移动方向。
 * @return 发生移动或合并返回 true；无变化返回 false 且总分不变。
 * @note 不生成新数字，也不记录历史；调用方应在成功移动后选择随机参数并调用 game_place_tile，
 *       需要保存历史时再显式调用 game_record。
 */
bool game_move(GameContext* game, Direction dir){
	MoveResult result=move_logic(game->matrix,dir);

	if(!result.moved){
		return false;
	}

	game->score += result.score;
	return true;
}

/**
 * @brief 将历史 current 指向的快照恢复到棋盘，并同步累计总分。
 * @param game 游戏上下文。
 * @return current 指向普通快照节点并恢复成功返回 true；没有可恢复的快照返回 false。
 * @note 不移动历史游标，不修改历史节点，只把棋盘和 game->score 恢复到当前快照的状态。
 *       空历史时 current 指向哨兵，history_reload 返回 false，棋盘和总分保持不变。
 *       可用于丢弃尚未提交的棋盘修改，也用于 game_place_tile、game_record 失败后的回滚。
 */
bool game_reload(GameContext* game) {
	if (history_reload(game->history, game->matrix)){
		game->score = history_current_state_score(game->history);
		return true;
	}

	return false;
}

/**
 * @brief 将当前棋盘和累计总分保存为历史快照，失败时尝试回滚。
 * @param game 游戏上下文。
 * @return GAME_TRANSACTION_SUCCESS 表示保存成功；
 *         GAME_TRANSACTION_FAILED_ROLLED_BACK 表示保存失败但已回滚；
 *         GAME_TRANSACTION_FAILED_ROLLBACK_FAILED 表示保存失败且无法回滚。
 * @note 保存失败时会调用 game_reload，把棋盘和总分恢复到 current 快照。
 *       回滚失败通常说明历史为空、没有可恢复的快照，此时棋盘和总分保持当前状态，
 *       调用方应销毁并重建游戏。
 */
GameTransactionResult game_record(GameContext* game){
	if (history_record(game->history, game->matrix, game->score)) {
		return GAME_TRANSACTION_SUCCESS;
	}
	
	if (game_reload(game)) {
		return GAME_TRANSACTION_FAILED_ROLLED_BACK;
	}

	return GAME_TRANSACTION_FAILED_ROLLBACK_FAILED;
}

/**
 * @brief 按调用方提供的空格序号和数字落子，失败时回滚未提交的棋盘和得分。
 * @param game 游戏上下文。
 * @param idx 第几个空格，从 0 开始，按行优先计数。
 * @param value 要放入的数字。
 * @return GAME_TRANSACTION_SUCCESS 表示落子成功；
 *         GAME_TRANSACTION_FAILED_ROLLED_BACK 表示落子失败但已回滚；
 *         GAME_TRANSACTION_FAILED_ROLLBACK_FAILED 表示落子失败且无法回滚。
 * @note 成功时只修改棋盘，不保存快照，也不修改累计总分；需要记录时由调用方调用 game_record。
 *       失败时会调用 game_reload，尝试将棋盘和总分恢复到 current 快照；
 *       没有当前快照时回滚失败，棋盘和总分保持当前状态。
 */
GameTransactionResult game_place_tile(GameContext* game, size_t idx, Tile value) {
	if(gen_tile(game->matrix,idx,value)){
		return GAME_TRANSACTION_SUCCESS;
	}

	if (game_reload(game)) {
		return GAME_TRANSACTION_FAILED_ROLLED_BACK;
	}

	return GAME_TRANSACTION_FAILED_ROLLBACK_FAILED;
}

/**
 * @brief 撤销到前一个快照并恢复棋盘和总分。
 * @param game 游戏上下文。
 * @return 存在可撤销状态返回 true；否则返回 false 且状态不变。
 */
bool game_undo(GameContext* game){
	if(!history_can_undo(game->history)){
		return false;
	}

	history_undo(game->history,game->matrix);

	game->score = history_current_state_score(game->history);

	return true;
}

/**
 * @brief 重做到后一个快照并恢复棋盘和总分。
 * @param game 游戏上下文。
 * @return 存在可重做状态返回 true；否则返回 false 且状态不变。
 */
bool game_redo(GameContext* game){
	if (!history_can_redo(game->history)) {
		return false;
	}

	history_redo(game->history, game->matrix);
	
	game->score = history_current_state_score(game->history);

	return true;
}
