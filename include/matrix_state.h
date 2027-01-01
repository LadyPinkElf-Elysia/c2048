#ifndef MATRIX_STATE_H
#define MATRIX_STATE_H

#include "types.h"
#include "matrix.h"

/**
 * @file matrix_state.h
 * @brief 棋盘快照结构及保存、恢复、销毁接口。
 */

/**
 * @brief 某一时刻的棋盘快照，包含棋盘尺寸、总分和深拷贝后的格子数据。
 * @note data 指向一段由快照函数拥有的连续内存，按行优先顺序保存各行幂次。
 *       快照的释放由 matrix_state_destroy 负责。
 */
typedef struct MatrixState {
	PositionValueType rows;    /**< 快照对应的棋盘行数。 */
	PositionValueType cols;    /**< 快照对应的棋盘列数。 */
	ScoreType score;           /**< 保存该快照时的累计总分。 */
	CellValue* data;           /**< 按行优先展开的一维格子值数组。 */
}MatrixState;

MatrixState* matrix_state_save(const Matrix* self, ScoreType score);
void matrix_state_load(Matrix* self, const MatrixState* state);
void matrix_state_destroy(MatrixState* state);

#endif //MATRIX_STATE_H
