#ifndef HISTORY_H
#define HISTORY_H

#include "types.h"
#include "matrix.h"
#include "matrix_state.h"
#include "linked_list.h"

/**
 * @file history.h
 * @brief 棋盘快照及历史游标结构的定义。
 */

/**
 * @brief 历史状态的游标信息。
 * @note list 指向由 linked_list_create 创建、用于存放快照节点的双向循环链表；
 *       history_destroy 会连同该链表对象一起销毁，因此该链表不能与其他历史对象共享，
 *       也不能在 history_destroy 之前由调用者单独销毁。
 *       current 应指向 list 中与当前棋盘对应的快照节点。
 */
typedef struct
{
	LinkedList *list;		 /**< 管理所有历史快照节点的链表。 */
	LinkedListNode *current; /**< 指向当前棋盘对应的快照节点。 */
	size_t capacity;		 /**< 历史最多保留的快照数量。 */
} History;

static inline MatrixState *history_current_state(History *history)
{
	return (MatrixState *)linked_list_data(history->current);
}

static inline ScoreType history_current_state_score(History *history)
{
	return history_current_state(history)->score;
}

History *history_create(LinkedList *list, size_t capacity);
void history_destroy(History *history);

bool history_can_undo(const History *history);
bool history_can_redo(const History *history);

bool history_reload(History *history, Matrix *matrix);
bool history_record(History *history, Matrix *matrix, ScoreType score);

void history_undo(History *history, Matrix *matrix);
void history_redo(History *history, Matrix *matrix);

#endif // HISTORY_H
