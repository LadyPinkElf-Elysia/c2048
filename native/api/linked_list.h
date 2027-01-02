#ifndef LINKED_LIST_H
#define LINKED_LIST_H

#include <stdlib.h>
#include <stdbool.h>

/**
 * @file linked_list.h
 * @brief 通用带哨兵双向循环链表接口。
 *
 * 结构约定：
 * - 哨兵：LinkedList 内嵌 sentinel，哨兵不保存有效数据，data 恒为 NULL。
 * - 循环：首节点的 prev 指向哨兵，尾节点的 next 指向哨兵；空表时哨兵的 prev、next 都指向自己。
 * - 双向：普通节点通过 prev、next 与前后节点相连；已摘除或未挂载节点的 prev、next 均为 NULL。
 * - 分层：push/insert/remove 提供常规容器操作，create_node/link/unlink/destroy_node 提供节点级控制。
 * - 复用：unlink 只摘除节点，不释放节点或 data，之后可重新 link，或单独 destroy_node。
 * - 所有权：destroy_data 必须非空；节点销毁时仅当 data 非 NULL 才调用它释放业务数据，
 *          data 为 NULL 表示没有需要释放的数据，此时跳过回调。
 * - 原子性：link/unlink 不分配内存、没有失败中间状态；前提满足时在单线程调用语义下原子完成。
 *          本模块不提供锁，多线程同时修改同一链表仍需调用者同步。
 */

/**
 * @brief 双向循环链表的普通节点。
 * @note data 是通用数据指针，链表不复制数据，也不检查其具体类型。
 *       普通节点由 linked_list_create_node 分配，哨兵节点内嵌在 LinkedList 中。
 *       未挂载或已摘除时 prev、next 均为 NULL。
 */
typedef struct LinkedListNode {
	struct LinkedListNode* prev; /**< 前驱节点；首节点的前驱是哨兵，未挂载节点为 NULL。 */
	struct LinkedListNode* next; /**< 后继节点；尾节点的后继是哨兵，未挂载节点为 NULL。 */
	void* data;                  /**< 节点保存的业务数据指针。 */
} LinkedListNode;

/**
 * @brief 带哨兵节点的通用双向循环链表。
 * @note LinkedList 对象和普通节点都由堆内存分配：linked_list_create 分配链表对象，
 *       linked_list_destroy 释放所有普通节点和链表对象本身。
 *       节点的非 NULL data 由 destroy_data 回调释放；回调必须非空，并与 data 的实际类型匹配。
 *       data 为 NULL 的节点不会触发回调。
 */
typedef struct{
	LinkedListNode sentinel; /**< 内嵌哨兵节点，空表时其 prev、next 都指向自己。 */
	size_t length;           /**< 普通节点数量，不包含哨兵。 */
	void (*destroy_data)(void* data); /**< 节点数据释放回调；仅 data 非 NULL 时调用，必须非空。 */
} LinkedList;

static inline LinkedListNode* linked_list_sentinel(LinkedList* list) {
    return &(list->sentinel);
}

static inline bool linked_list_is_sentinel(const LinkedList* list,const LinkedListNode* node) {
    return node == &(list->sentinel);
}

static inline LinkedListNode* linked_list_head(const LinkedList* list) {
    return list->sentinel.next;
}

static inline LinkedListNode* linked_list_tail(const LinkedList* list) {
    return list->sentinel.prev;
}

static inline size_t linked_list_length(const LinkedList* list) {
    return list->length;
}

static inline bool linked_list_is_empty(const LinkedList* list) {
    return list->length == 0;
}

static inline LinkedListNode* linked_list_prev(const LinkedListNode* node) {
    return node->prev;
}

static inline LinkedListNode* linked_list_next(const LinkedListNode* node) {
    return node->next;
}

static inline void* linked_list_data(const LinkedListNode* node) {
    return node->data;
}

LinkedListNode* linked_list_create_node(void* data);
void linked_list_destroy_node(LinkedList* list, LinkedListNode* node);

void linked_list_link(LinkedList* list, LinkedListNode* prev_node, LinkedListNode* node, LinkedListNode* next_node);
void linked_list_unlink(LinkedList* list, LinkedListNode* node);

void linked_list_remove(LinkedList* list, LinkedListNode* node);

/**
 * @brief 摘除并销毁 [start, stop) 区间内的普通节点及其非 NULL 数据。
 * @param list 节点所属的非空链表。
 * @param start 区间首节点；必须属于 list，或者是与 stop 相同的空区间哨兵/节点。
 * @param stop 区间尾后的第一个节点；必须从 start 沿 next 可达，可以是哨兵。
 * @pre list、start、stop 非 NULL；start 与 stop 属于 list；stop 不在被删除区间内。
 * @note 左闭右开，stop 本身不会被删除；start == stop 时什么也不做。
 *       区间内的节点会先与链表断开，再逐个调用 destroy_data（仅 data 非 NULL）
 *       并释放节点内存，list->length 随之减少。时间复杂度 O(区间节点数)。
 */
void linked_list_remove_range(LinkedList* list,LinkedListNode* start,LinkedListNode* stop);

LinkedList* linked_list_create(void (*destroy_data)(void* data));
void linked_list_destroy(LinkedList* list);

/**
 * @brief 释放链表中的所有普通节点及其非 NULL 数据，但保留链表对象本身。
 * @param list 非 NULL 且有效的链表。
 * @note 逐个调用 destroy_data（仅 data 非 NULL）并释放节点，length 归零；
 *       哨兵恢复为空表状态，destroy_data 回调和链表对象仍可继续使用。
 */
void linked_list_clear(LinkedList* list);

void linked_list_push_back(LinkedList* list, LinkedListNode* back_node);
void linked_list_push_front(LinkedList* list, LinkedListNode* front_node);

void linked_list_insert_before(LinkedList* list, LinkedListNode* anchor, LinkedListNode* before_node);
void linked_list_insert_after(LinkedList* list, LinkedListNode* anchor, LinkedListNode* after_node);

#endif //LINKED_LIST_H
