#include "../include/history.h"


/**
 * @file history.c
 * @brief 棋盘历史快照的创建、记录、撤销、重做、裁剪和销毁实现。
 */

 /**
 * @brief 返回 HistoryModule 的 current 指向的当前快照。
  * @param history 历史对象，current 必须指向普通快照节点。
  * @return 当前节点的 MatrixState 指针。
  */
MatrixState* history_current_state(HistoryModule* history) {
	return (MatrixState*)history->current->data;
}

/**
 * @brief 返回 HistoryModule 当前快照保存的累计总分。
 * @param history 历史对象，current 必须指向普通快照节点。
 * @return 当前快照的 score。
 */
ScoreType history_current_state_score(HistoryModule* history) {
	return history_current_state(history)->score;
}

/**
 * @brief 为已经创建的链表分配 HistoryModule。
 * @param list 已初始化且设置好数据释放回调的链表。
 * @param capacity 最多保留的快照数量，0 表示不限制。
 * @return 分配成功返回 HistoryModule，失败返回 NULL。
 * @note 创建后 current 指向哨兵；历史销毁时会释放链表对象本身。
 */
HistoryModule* history_create(LinkedList* list, size_t capacity) {
	HistoryModule* history = (HistoryModule*)malloc(sizeof(HistoryModule));
	if (history == NULL) {
		return NULL;
	}

	history->list = list;
	history->current = linked_list_sentinel(list);
	history->capacity = capacity;

	return history;
}

/**
 * @brief 释放所有快照节点、链表对象和 HistoryModule 对象。
 * @param history 有效历史对象。
 */
void history_destroy(HistoryModule* history) {
	linked_list_destroy(history->list);
	free(history);
}

/**
 * @brief 判断游标之前是否还有可撤销的普通节点。
 * @param history 历史对象。
 * @return 可以撤销返回 true，否则返回 false。
 */
bool history_can_undo(const HistoryModule* history) {
	return history->current->prev != linked_list_sentinel(history->list);
}

/**
 * @brief 判断游标之后是否还有可重做的普通节点。
 * @param history 历史对象。
 * @return 可以重做返回 true，否则返回 false。
 */
bool history_can_redo(const HistoryModule* history) {
	return history->current->next != linked_list_sentinel(history->list);
}

/**
 * @brief 删除 current 后面的所有旧重做节点。
 * @param history 历史对象；current 保持不变。
 */
static void history_truncate(HistoryModule* history) {
	while (history->current->next != linked_list_sentinel(history->list)) {
		linked_list_remove(history->list, history->current->next);
	}
}

/**
 * @brief 按 capacity 从最旧端裁剪快照，capacity 为 0 时不限制。
 * @param history 历史对象，调用时 current 应位于最新尾部。
 */
static void history_prune(HistoryModule* history) {
	//不限长度
	if (history->capacity == 0) {
		return;
	}

	while (linked_list_length(history->list) > history->capacity) {
		linked_list_remove(history->list, linked_list_head(history->list));
	}
}

/**
 * @brief 将 current 指向的快照恢复到棋盘。
 * @param history 历史对象；current 可以指向哨兵，此时函数返回 false。
 * @param matrix 目标棋盘，尺寸必须与快照一致。
 * @return 成功恢复棋盘返回 true；空历史、current 指向哨兵时返回 false。
 * @note 只恢复棋盘格子，不移动游标，也不修改历史节点或累计总分。
 */
bool history_reload(HistoryModule* history, Matrix* matrix) {
	if (history->current == linked_list_sentinel(history->list)) {
		return false;
	}
	
	matrix_state_load(matrix, history_current_state(history));
	return true;
}

/**
 * @brief 保存当前棋盘与总分，追加新快照并维护游标和容量。
 * @param history 历史对象。
 * @param matrix 要保存的棋盘。
 * @param score 当前累计总分。
 * @return 快照和节点分配成功返回 true，否则返回 false 且历史不变。
 * @note 先分配成功再截断旧重做分支，最后尾插新快照并裁剪最旧历史。
 */
bool history_record(HistoryModule* history, Matrix* matrix, ScoreType score) {
	MatrixState* state = matrix_state_save(matrix, score);
	if (state == NULL) {
		return false;
	}

	LinkedListNode* node = linked_list_create_node(state);
	if (node == NULL) {
		matrix_state_destroy(state);
		return false;
	}

	history_truncate(history);

	linked_list_push_back(history->list, node);
	history->current = node;

	history_prune(history);

	return true;
}

/**
 * @brief 将游标移到前驱，并把该快照恢复到棋盘。
 * @param history 历史对象。
 * @param matrix 目标棋盘。
 * @note 调用前必须保证 history_can_undo(history) 为 true。
 */
void history_undo(HistoryModule* history, Matrix* matrix) {
	history->current = history->current->prev;
	history_reload(history, matrix);
}

/**
 * @brief 将游标移到后继，并把该快照恢复到棋盘。
 * @param history 历史对象。
 * @param matrix 目标棋盘。
 * @note 调用前必须保证 history_can_redo(history) 为 true。
 */
void history_redo(HistoryModule* history, Matrix* matrix) {
	history->current = history->current->next;
	history_reload(history, matrix);
}
