/**
 * @file matrix.c
 * @brief Matrix 对象及其行数据的创建和销毁。
 */

#include "../include/matrix.h"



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
Matrix* matrix_create(PositionValueType rows, PositionValueType cols, const CellValue* data) {
	Matrix* self = (Matrix*)malloc(sizeof(Matrix));
	if (self == NULL) {
		return NULL;
	}

	self->rows = rows;
	self->cols = cols;

	size_t count = (size_t)rows * cols;
	self->data = (CellValue*)malloc(count * sizeof(CellValue));
	if (self->data == NULL) {
		free(self);
		return NULL;
	}

	if (data != NULL) {
		memcpy(self->data, data, count * sizeof(CellValue));
	}
	else {
		memset(self->data, VALUE_EMPTY, count * sizeof(CellValue));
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
	free(self->data);
	free(self);
}

static inline size_t position_to_index(const Matrix* self, PositionValueType r, PositionValueType c) {
	return (size_t)r * self->cols + c;
}

/**
 * @brief 读取指定位置的格子幂次。
 * @param self 有效棋盘指针。
 * @param r 行号，调用者必须保证合法。
 * @param c 列号，调用者必须保证合法。
 * @return self->data[r][c]。
 */
CellValue matrix_get_cell(const Matrix* self, PositionValueType r, PositionValueType c) {
	return self->data[position_to_index(self,r,c)];
}

/**
 * @brief 设置指定位置的格子幂次。
 * @param self 有效棋盘指针。
 * @param r 行号，调用者必须保证合法。
 * @param c 列号，调用者必须保证合法。
 * @param value 要写入的幂次值。
 */
void matrix_set_cell(Matrix* self, PositionValueType r, PositionValueType c, CellValue value) {
	self->data[position_to_index(self, r, c)] = value;
}
