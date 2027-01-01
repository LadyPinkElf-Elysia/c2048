#include "../include/matrix_state.h"

/**
 * @file matrix_state.c
 * @brief 棋盘快照的保存、恢复和销毁实现。
 */

/**
 * @brief 将棋盘行列坐标转换成行优先的一维下标。
 * @param self 提供 cols 的棋盘或快照所在棋盘指针。
 * @param r 行号，调用者必须保证合法。
 * @param c 列号，调用者必须保证合法。
 * @return 一维数组中的下标 (size_t)r * matrix_get_cols(self) + c。
 */
static inline size_t position_to_index(const Matrix* self, PositionValueType r, PositionValueType c) {
	return (size_t)r * matrix_get_cols(self) + c;
}

 /**
  * @brief 深拷贝棋盘数据及指定总分，生成一份独立快照。
  * @param self 待保存的棋盘，调用者需保证其非空且内部存储有效。
  * @param score 要保存到快照中的累计总分。
  * @return 保存成功返回 MatrixState 指针；任一内存分配失败返回 NULL。
  * @note 从扁平棋盘按行优先逐格复制到一维 CellValue 快照数组，调用者负责用
  *       matrix_state_destroy 释放返回的快照。失败时已分配内存均被清理。
  */
MatrixState* matrix_state_save(const Matrix* self, ScoreType score) {
	MatrixState* state = (MatrixState*)malloc(sizeof(MatrixState));
	if (state == NULL) {
		return NULL;
	}

	state->data = (CellValue*)malloc(matrix_cell_count(self) * sizeof(CellValue));
	if (state->data == NULL) {
		free(state);
		return NULL;
	}

	state->rows = matrix_get_rows(self);
	state->cols = matrix_get_cols(self);
	state->score = score;

	//逐格读取，按行优先展开为一维存储
	for (PositionValueType r = 0; r < matrix_get_rows(self); r++) {
		for (PositionValueType c = 0; c < matrix_get_cols(self); c++) {
			state->data[position_to_index(self,r,c)] = matrix_get_cell(self, r, c);
		}
	}

	return state;
}

/**
 * @brief 将快照中的棋盘数据恢复到当前棋盘。
 * @param self 待恢复的棋盘，必须为非空的有效棋盘指针。
 * @param state 待恢复的快照，必须为非空且由矩阵快照函数创建。
 * @pre self 和 state 均非空，且 state->rows、state->cols 分别等于 self->rows、self->cols。
 * @note 按行优先顺序把一维数据逐格写回棋盘，函数没有返回值，也不校验尺寸或空指针。
 *       只恢复格子数据，不恢复总分；调用者必须保证尺寸一致，并在恢复后使用
 *       state->score 同步自己的累计得分。尺寸不一致时行为未定义。
 */
void matrix_state_load(Matrix* self, const MatrixState* state) {
	for (PositionValueType r = 0; r < matrix_get_rows(self); r++) {
		for (PositionValueType c = 0; c < matrix_get_cols(self); c++) {
			matrix_set_cell(self, r, c, state->data[position_to_index(self, r, c)]);
		}
	}
}

/**
 * @brief 销毁棋盘快照并释放其数据区。
 * @param state 非空且由矩阵快照函数成功创建的快照指针。
 * @note 会先释放 data 指向的连续数组，再释放 MatrixState 结构体本身；不检查空指针，
 *       传入 NULL 会导致解引用空指针。
 *       销毁后原指针失效，不得再次访问。
 */
void matrix_state_destroy(MatrixState* state) {
	free(state->data);
	free(state);
}
