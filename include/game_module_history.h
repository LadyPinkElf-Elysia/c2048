#ifndef GAME_MODULE_HISTORY_H
#define GAME_MODULE_HISTORY_H

#include <stddef.h>
#include <stdbool.h>

#include "types.h"
#include "matrix.h"

/**
 * @brief 可选的历史模块。
 * @note ctx 指向模块私有状态；函数指针由具体实现填充。
 *       record 只读取棋局状态，reload、undo、redo 通过 score 指针同步累计总分。
 */
typedef struct GameModuleHistory {
	void* ctx;

	bool (*record)(void* ctx, Matrix* matrix, ScoreType score);
	bool (*reload)(void* ctx, Matrix* matrix, ScoreType* score);
	bool (*undo)(void* ctx, Matrix* matrix, ScoreType* score);
	bool (*redo)(void* ctx, Matrix* matrix, ScoreType* score);
} GameModuleHistory;

GameModuleHistory* game_module_history_create(size_t capacity);
void game_module_history_destroy(GameModuleHistory* module);

#endif //GAME_MODULE_HISTORY_H