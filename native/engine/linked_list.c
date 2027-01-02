#include "../api/linked_list.h"

/**
 * @file linked_list.c
 * @brief 通用带哨兵双向循环链表实现。
 */

/**
 * @brief 分配一个尚未挂载的普通节点。
 * @param data 节点要保存的数据指针，可以为 NULL；链表不会复制该数据。
 * @return 分配成功返回新节点，分配失败返回 NULL。
 * @note 新节点的 prev、next 均为 NULL，是独立的未挂载状态。
 *       之后可以通过 push/insert/link 挂载；非 NULL 的 data 由将来挂载到的链表通过 destroy_data 释放。
 */
LinkedListNode *linked_list_create_node(void *data)
{
	LinkedListNode *node = (LinkedListNode *)malloc(sizeof(LinkedListNode));
	if (node == NULL)
	{
		return NULL;
	}

	node->prev = NULL;
	node->next = NULL;
	node->data = data;

	return node;
}

/**
 * @brief 调用 destroy_data 释放非 NULL 节点数据，并释放未挂载或已经摘除的节点。
 * @param list 提供 destroy_data 回调的非空链表，回调必须非空且可调用。
 * @param node 非空的普通节点；必须是未挂载节点或已经从链表中摘除的节点，不能是哨兵。
 * @pre list != NULL、list->destroy_data != NULL、node != NULL。
 * @note node->data 非 NULL 时调用 list->destroy_data(node->data)；
 *       node->data 为 NULL 时跳过回调，随后释放 node 本身。
 *       本函数不修改相邻节点，也不减少 list->length，不能直接用于仍在链表中的节点。
 *       对已摘除节点，这是“放弃复用并释放”的路径；若还需复用节点，不应调用本函数。
 */
void linked_list_destroy_node(LinkedList *list, LinkedListNode *node)
{
	// 释放节点数据（如有），再释放节点本身
	if (node->data != NULL)
	{
		list->destroy_data(node->data);
	}
	free(node);
}

/**
 * @brief 将未挂载节点挂载到两个相邻节点之间，并增加链表长度。
 * @param list 目标链表。
 * @param prev_node 插入位置的前驱节点。
 * @param node 待挂载的未挂载节点。
 * @param next_node 插入位置的后继节点。
 * @pre list、prev_node、node、next_node 均非 NULL；prev_node 与 next_node 必须相邻且属于 list；
 *      node 未挂载到任何链表且不是哨兵。
 * @note 只调整节点指针并执行 list->length++，不分配内存，也没有失败路径。
 *       前提满足时视为单线程语义下的一次原子挂载，但不是线程同步原语。
 *       不得对已经挂载的节点再次调用，否则会覆盖旧链接并破坏原链表。
 *       若节点从其他链表迁移而来，两边的 destroy_data 都必须能正确释放该节点 data。
 */
void linked_list_link(LinkedList *list, LinkedListNode *prev_node, LinkedListNode *node, LinkedListNode *next_node)
{
	// 挂载节点

	// 先让节点和两个相邻节点链接
	node->prev = prev_node;
	node->next = next_node;

	// 再改变原来相邻节点的链接关系
	prev_node->next = node;
	next_node->prev = node;

	list->length++;
}

/**
 * @brief 从链表中摘除一个普通节点并减少链表长度，不释放节点或其数据。
 * @param list 节点所属的非空链表。
 * @param node 非空且已经挂载到 list 的普通节点，不能是哨兵。
 * @pre node 确实属于 list。
 * @note 重新连接 node 的前后节点，将 node->prev、node->next 置为 NULL，并执行 list->length--。
 *       不释放 node->data，也不释放 node 本身；没有内存分配和失败路径，前提满足时
 *       在单线程调用语义下原子完成摘除。
 *       返回后 node 是独立节点，可重新 link、转移到兼容的链表，或交给 linked_list_destroy_node 释放。
 *       不能再次对同一节点调用 unlink，因为其 prev、next 已经是 NULL。
 */
void linked_list_unlink(LinkedList *list, LinkedListNode *node)
{
	// 卸载节点，和挂载的顺序相反

	// 先改变被卸载节点的前驱和后继的链接关系
	(node->prev)->next = node->next;
	(node->next)->prev = node->prev;

	// 再断开卸载节点的链接
	node->prev = NULL;
	node->next = NULL;

	list->length--;
}

/**
 * @brief 从链表中摘除一个普通节点，并释放其数据和节点内存。
 * @param list 节点所属的非空链表。
 * @param node 非空且已经挂载到 list 的普通节点。
 * @pre list、node 非 NULL；node 属于 list 且不是哨兵；list->destroy_data 必须非空。
 * @note 高层便捷组合：先 linked_list_unlink 摘链并减少长度，再 linked_list_destroy_node
 *       data 非 NULL 时通过 destroy_data 释放数据，随后释放节点。
 *       返回后 node 及其 data 均失效，无法复用。
 *       如果需要保留节点和 data 供以后使用，应只调用 linked_list_unlink。
 */
void linked_list_remove(LinkedList *list, LinkedListNode *node)
{
	linked_list_unlink(list, node);
	linked_list_destroy_node(list, node);
}

/**
 * @brief 摘除并销毁 [start, stop) 区间内的普通节点及其非 NULL 数据。
 * @param list 节点所属的非空链表。
 * @param start 区间首节点；必须属于 list，或者是与 stop 相同的空区间哨兵/节点。
 * @param stop 区间尾后的第一个节点；必须从 start 沿 next 可达，可以是哨兵。
 * @pre list、start、stop 非 NULL；start 与 stop 属于 list；stop 不在被删除区间内。
 * @note 左闭右开，stop 本身保留。先把 before(start) 与 stop 接好，再一次遍历区间：
 *       保存 next、清空节点链接、调用 destroy_node、减少 length。
 *       区间内 data 为 NULL 的节点只释放节点，不调用 destroy_data。
 *       时间复杂度 O(区间节点数)，不分配内存，也没有失败路径。
 */
void linked_list_remove_range(LinkedList *list, LinkedListNode *start, LinkedListNode *stop)
{
	if (start == stop)
	{
		return;
	}

	LinkedListNode *before = start->prev;
	before->next = stop;
	stop->prev = before;

	LinkedListNode *node = start;
	while (node != stop)
	{
		LinkedListNode *next = node->next;
		node->prev = NULL;
		node->next = NULL;

		linked_list_destroy_node(list, node);
		
		list->length--;
		node = next;
	}
}

/**
 * @brief 将链表哨兵复位为空表状态，不释放已有普通节点，也不修改 destroy_data。
 * @param list 非空且尚未挂载节点的待初始化链表。
 * @note 哨兵的 prev、next 都指向自己，length 置零，data 置为 NULL。
 *       本函数只用于 linked_list_create 分配链表后的初始化，不释放任何普通节点。
 */
static inline void linked_list_create_empty(LinkedList *list)
{
	// 空表时哨兵的上一个是自己，下一个也是自己
	list->sentinel.prev = linked_list_sentinel(list);
	list->sentinel.next = linked_list_sentinel(list);
	list->length = 0;
	// 哨兵的值无意义
	list->sentinel.data = NULL;
}

/**
 * @brief 分配并初始化一个空链表，并保存节点数据释放回调。
 * @param destroy_data 节点数据释放回调，必须非空；仅当被销毁节点的 data 非 NULL 时调用。
 * @return 分配成功返回新的 LinkedList 对象，malloc 失败返回 NULL。
 * @pre destroy_data != NULL；本函数不额外检查回调是否为空。
 * @note 链表不复制 data，回调必须与非 NULL data 的实际类型匹配。
 *       data 为 NULL 的节点在销毁时跳过回调，因此不要求回调处理 NULL。
 *       返回的链表对象由 linked_list_destroy 释放。
 */
LinkedList *linked_list_create(void (*destroy_data)(void *data))
{
	LinkedList *list = (LinkedList *)malloc(sizeof(LinkedList));
	if (list == NULL)
	{
		return NULL;
	}

	linked_list_create_empty(list);

	list->destroy_data = destroy_data;

	return list;
}

/**
 * @brief 释放链表中的所有普通节点及其非 NULL 数据，使链表回到可继续使用的空表状态。
 * @param list 非 NULL 且有效的链表。
 * @note 通过 linked_list_remove_range(head, sentinel) 逐个销毁普通节点；data 为 NULL 的
 *       节点跳过 destroy_data。完成后 length 为 0，哨兵的 prev、next 都指向自己，
 *       destroy_data 回调和链表对象本身保持不变。
 */
void linked_list_clear(LinkedList *list)
{
	linked_list_remove_range(list, linked_list_head(list), linked_list_sentinel(list));
}

/**
 * @brief 释放链表中的所有普通节点及其数据，并释放链表对象本身。
 * @param list 由 linked_list_create 成功返回的链表指针。
 * @pre list 非 NULL 且尚未被销毁；list->destroy_data 必须非空。
 * @note 先通过 linked_list_clear 释放所有普通节点（data 非 NULL 时调用 destroy_data），
 *       再释放 list；返回后 list 和所有旧节点指针均失效，不能再访问。
 */
void linked_list_destroy(LinkedList *list)
{
	linked_list_clear(list);
	free(list);
}

/**
 * @brief 将未挂载节点插入到链表尾部，即哨兵之前。
 * @param list 目标链表。
 * @param back_node 尚未挂载的普通节点，不能是哨兵。
 * @pre list、back_node 非 NULL；back_node 未挂载到任何链表。
 * @note 等价于以哨兵为锚点调用 linked_list_insert_before。
 */
void linked_list_push_back(LinkedList *list, LinkedListNode *back_node)
{
	linked_list_link(list, linked_list_tail(list), back_node, linked_list_sentinel(list));
}

/**
 * @brief 将未挂载节点插入到链表头部，即哨兵之后。
 * @param list 目标链表。
 * @param front_node 尚未挂载的普通节点，不能是哨兵。
 * @pre list、front_node 非 NULL；front_node 未挂载到任何链表。
 * @note 等价于以哨兵为锚点调用 linked_list_insert_after。
 */
void linked_list_push_front(LinkedList *list, LinkedListNode *front_node)
{
	linked_list_link(list, linked_list_sentinel(list), front_node, linked_list_head(list));
}

/**
 * @brief 将未挂载节点插入到指定锚点之前。
 * @param list 目标链表。
 * @param anchor 锚点节点，必须属于 list，可以是哨兵。
 * @param before_node 尚未挂载的普通节点，不能是哨兵。
 * @pre list、anchor、before_node 非 NULL；anchor 属于 list；before_node 未被挂载。
 * @note 通过 linked_list_link 在 anchor->prev 与 anchor 之间挂载。
 */
void linked_list_insert_before(LinkedList *list, LinkedListNode *anchor, LinkedListNode *before_node)
{
	linked_list_link(list, anchor->prev, before_node, anchor);
}

/**
 * @brief 将未挂载节点插入到指定锚点之后。
 * @param list 目标链表。
 * @param anchor 锚点节点，必须属于 list，可以是哨兵。
 * @param after_node 尚未挂载的普通节点，不能是哨兵。
 * @pre list、anchor、after_node 非 NULL；anchor 属于 list；after_node 未被挂载。
 * @note 通过 linked_list_link 在 anchor 与 anchor->next 之间挂载。
 */
void linked_list_insert_after(LinkedList *list, LinkedListNode *anchor, LinkedListNode *after_node)
{
	linked_list_link(list, anchor, after_node, anchor->next);
}
