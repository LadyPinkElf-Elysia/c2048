#include "../include/tile.h"

/**
 * @file tile.c
 * @brief 空格数量统计和按指定下标放置格子的实现。
 */

/**
 * @brief 统计棋盘中空格的数量。
 * @param self 有效的棋盘指针。
 * @return 幂次等于 VALUE_EMPTY 的格子数量。
 */
size_t get_empty_count(const Matrix* self) {
	size_t empty_count = 0;

	for (PositionValueType r = 0; r < matrix_get_rows(self); r++) {
		for (PositionValueType c = 0; c < matrix_get_cols(self); c++) {
			if (matrix_get_cell(self, r, c) == VALUE_EMPTY) {
				empty_count += 1;
			}
		}
	}

	return empty_count;
}

/**
 * @brief 在第 idx 个空格中放入指定数字。
 * @param self 有效棋盘指针。
 * @param idx 空格序号，从 0 开始，按行优先顺序计数。
 * @param cell_value 要放入的格子幂次，通常为 TILE_2 或 TILE_4。
 * @return 找到第 idx 个空格并写入返回 true；idx 超过空格数量返回 false，棋盘不变。
 * @note 随机下标和数字由调用者提供；本函数不修改历史与总分。
 */
bool gen_tile(Matrix* self, size_t idx, Tile cell_value) {
	size_t empty_count = 0;

	for (PositionValueType r = 0; r < matrix_get_rows(self); r++) {
		for (PositionValueType c = 0; c < matrix_get_cols(self); c++) {
			if (matrix_get_cell(self, r, c) == VALUE_EMPTY) {
				if (empty_count == idx) {
					matrix_set_cell(self, r, c, cell_value);
					return true;
				}
				empty_count += 1;
			}
		}
	}

	return false;
}
