#include "../include/game_module_history.h"
#include "../include/history.h"
#include "../include/linked_list.h"
#include "../include/matrix_state.h"

#include <stdlib.h>

/**
 * @file game_module_history.c
 * @brief 将现有 HistoryModule 实现适配为可选的 Game 模块。
 */

 /** @brief 释放链表节点中保存的 MatrixState。 */
static void destroy_state(void* data) {
	matrix_state_destroy((MatrixState*)data);
}

/** @brief 保存当前棋盘和累计总分。 */
static bool module_record(void* ctx,Matrix* matrix,ScoreType score) {
	HistoryModule* history = (HistoryModule*)ctx;
	return history_record(history, matrix, score);
}

/** @brief 将 current 快照恢复到棋盘并同步累计总分。 */
static bool module_reload(void* ctx,Matrix* matrix,ScoreType* score) {
	HistoryModule* history = (HistoryModule*)ctx;

	if (!history_reload(history, matrix)) {
		return false;
	}

	*score = history_current_state_score(history);
	return true;
}

/** @brief 撤销到前一个快照并同步累计总分。 */
static bool module_undo(void* ctx,Matrix* matrix,ScoreType* score) {
	HistoryModule* history = (HistoryModule*)ctx;

	if (!history_can_undo(history)) {
		return false;
	}

	history_undo(history, matrix);
	*score = history_current_state_score(history);
	return true;
}

/** @brief 重做到后一个快照并同步累计总分。 */
static bool module_redo(void* ctx,Matrix* matrix,ScoreType* score) {
	HistoryModule* history = (HistoryModule*)ctx;

	if (!history_can_redo(history)) {
		return false;
	}

	history_redo(history, matrix);
	*score = history_current_state_score(history);
	return true;
}

/**
 * @brief 创建历史模块，内部拥有链表、HistoryModule 和快照。
 * @param capacity 最多保留的快照数量；0 表示不限制。
 * @return 分配成功返回模块指针；失败返回 NULL，且不留下半初始化模块。
 * @note 模块创建后历史为空；首次使用前仍需调用 game_record 保存初始快照。
 *       模块由调用方通过 game_module_history_destroy 释放。
 */
GameModuleHistory* game_module_history_create(size_t capacity) {
	GameModuleHistory* module =
		(GameModuleHistory*)malloc(sizeof(GameModuleHistory));
	if (module == NULL) {
		return NULL;
	}

	LinkedList* list = linked_list_create(destroy_state);
	if (list == NULL) {
		free(module);
		return NULL;
	}

	HistoryModule* history = history_create(list, capacity);
	if (history == NULL) {
		linked_list_destroy(list);
		free(module);
		return NULL;
	}

	module->ctx = history;
	module->record = module_record;
	module->reload = module_reload;
	module->undo = module_undo;
	module->redo = module_redo;

	return module;
}

/**
 * @brief 销毁历史模块及其内部快照、LinkedList 和 HistoryModule。
 * @param module 历史模块指针，可以为 NULL。
 * @note 销毁后必须先从任何 GameConfig 中移除该模块或不再使用相关 GameContext。
 */
void game_module_history_destroy(GameModuleHistory* module) {
	if (module == NULL) {
		return;
	}

	history_destroy((HistoryModule*)module->ctx);
	free(module);
}
