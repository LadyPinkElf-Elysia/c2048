#ifndef MATRIX_H
#define MATRIX_H

#include "types.h"
#include "constants.h"


/**
 * @brief 棋盘矩阵对象。
 * @note data 中的每个元素保存的是格子的幂次值，而不是实际数字。
 *       data 是 matrix 模块的内部存储，其他模块应通过矩阵访问器读写格子，
 *       避免依赖具体的二维或一维布局。
 */
typedef struct {
	PositionValueType rows;          /**< 棋盘行数。 */
	PositionValueType cols;          /**< 棋盘列数。 */
	CellValue* data;              /**< 按行优先连续存储的一维格子值数组。 */
}Matrix;

static inline PositionValueType matrix_get_rows(const Matrix* self) {
	return self->rows;
}

static inline PositionValueType matrix_get_cols(const Matrix* self) {
	return self->cols;
}

static inline size_t matrix_cell_count(const Matrix* self) {
	return (size_t)self->rows * self->cols;
}

static inline size_t position_to_index(const Matrix* self, PositionValueType r, PositionValueType c) {
	return (size_t)r * self->cols + c;
}

Matrix* matrix_create(PositionValueType rows, PositionValueType cols, const CellValue* data);
void matrix_destroy(Matrix* self);

CellValue matrix_get_cell(const Matrix* self, PositionValueType r, PositionValueType c);
void matrix_set_cell(Matrix* self, PositionValueType r, PositionValueType c, CellValue value);

#endif //MATRIX_H
