/**
 * @file matrix.c
 * @brief Matrix 对象及其行数据的创建和销毁。
 */

#include "../include/matrix.h"


 /**
  * @brief 分配并初始化棋盘的一行数据。
  * @param cols 该行的列数。
  * @param data 初始数据首地址；为 NULL 时将该行清零，否则复制 cols 个格子值。
  * @return 分配并初始化成功返回行指针，内存分配失败返回 NULL。
  * @note 返回的行内存由调用者负责释放；函数不会保存 data 指针。
  */
static inline CellValue* create_row(PositionValueType cols, const CellValue* data) {
	CellValue* row = (CellValue*)malloc(cols * sizeof(CellValue));
	if (row == NULL) {
		return NULL;
	}

	if (data != NULL) {
		memcpy(row, data, cols * sizeof(CellValue));
	}
	else {
		memset(row, VALUE_EMPTY, cols * sizeof(CellValue));
	}

	return row;
}

/**
 * @brief 释放二维棋盘中已分配的前 count 行。
 * @param matrix 非空的行指针数组，前 count 项必须是已经分配的行。
 * @param count 要释放的行数，不能超过实际已分配的行数。
 * @pre matrix 非 NULL，count 不超过实际已分配的行数。
 * @note 本函数只释放每个行指针指向的内存，不释放 matrix 数组本身。
 *       它不检查 matrix 是否为 NULL。创建棋盘失败时用于回滚已分配的行，
 *       也用于销毁完整棋盘。
 */
static inline void free_rows(CellValue** matrix, PositionValueType count) {
	for (PositionValueType i = 0; i < count; i++) {
		free(matrix[i]);
	}
}

/**
 * @brief 创建并初始化一个棋盘对象。
 * @param rows 行数，调用者必须保证在 1～MAX_ROWS 之间。
 * @param cols 列数，调用者必须保证在 1～MAX_COLS 之间。
 * @param data 可选的二维初始数据；非 NULL 时按行深拷贝，NULL 时创建全空棋盘。
 * @return 所有内存分配成功时返回新的 Matrix 对象；任一 malloc 失败返回 NULL。
 * @pre rows、cols 必须是棋盘支持的合法尺寸；data 非 NULL 时必须提供 rows × cols 个格子值。
 * @note 创建失败时会释放此前已分配的全部内存，不会返回半初始化的对象。
 *       函数本身不校验行列范围。
 */
Matrix* matrix_create(PositionValueType rows, PositionValueType cols, const CellValue data[rows][cols]) {
	Matrix* self = (Matrix*)malloc(sizeof(Matrix));
	if (self == NULL) {
		return NULL;
	}

	self->rows = rows;
	self->cols = cols;

	self->data = (CellValue**)malloc(rows * sizeof(CellValue*));
	if (self->data == NULL) {
		free(self);
		return NULL;
	}

	for (PositionValueType i = 0; i < rows; i++) {
		const CellValue* src = (data != NULL) ? data[i] : NULL;
		self->data[i] = create_row(cols, src);

		if (self->data[i] == NULL) {
			free_rows(self->data, i);
			free(self->data);
			free(self);
			return NULL;
		}
	}

	return self;
}

/**
 * @brief 销毁棋盘对象并释放其所有行内存。
 * @param self 非空且由 matrix_create 成功创建的棋盘指针。
 * @pre self 非 NULL，且其 data 行指针数组和各行内存均有效。
 * @note 本函数不检查空指针。销毁后 self 及其 data 行指针都不再有效，
 *       不能再次访问或重复销毁。
 */
void matrix_destroy(Matrix* self) {
	free_rows(self->data, self->rows);
	free(self->data);
	free(self);
}

/**
 * @brief 读取指定位置的格子幂次。
 * @param self 有效棋盘指针。
 * @param r 行号，调用者必须保证合法。
 * @param c 列号，调用者必须保证合法。
 * @return self->data[r][c]。
 */
CellValue matrix_get_cell(const Matrix* self, PositionValueType r, PositionValueType c) {
	return self->data[r][c];
}

/**
 * @brief 设置指定位置的格子幂次。
 * @param self 有效棋盘指针。
 * @param r 行号，调用者必须保证合法。
 * @param c 列号，调用者必须保证合法。
 * @param value 要写入的幂次值。
 */
void matrix_set_cell(Matrix* self, PositionValueType r, PositionValueType c, CellValue value) {
	self->data[r][c] = value;
}
