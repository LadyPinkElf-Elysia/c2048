#include "../include/logic.h"


/**
 * @file logic.c
 * @brief 2048 棋盘的扫描、压缩、合并和计分逻辑。
 */

 /**
  * @brief 判断坐标是否位于棋盘矩阵的有效范围内
  * @param self 棋盘矩阵指针
  * @param pos  待判断的行列坐标指针
  * @return 坐标在范围内返回 true，否则返回 false
  */
static inline bool in_range(const Matrix* self, const Position* pos) {
	return (pos->r >= 0 && pos->r < matrix_get_rows(self)) && (pos->c >= 0 && pos->c < matrix_get_cols(self));
}

/**
 * @brief 从 pos 出发，沿 dir 的反向增量方向扫描，寻找下一个非空格子
 * @param self         棋盘矩阵指针
 * @param pos          起始坐标指针（不检查起始点本身，从下一格开始扫）
 * @param dir          扫描方向
 * @param[out] notZeroCell  输出参数；找到时写入非空格子的坐标和值
 * @return 找到非空格子返回 true；越界仍未找到返回 false
 */
static bool next_not_zero_cell(const Matrix* self, const Position* pos, const Direction dir, Cell* notZeroCell) {
	Position next_pos = *pos;

	MoveDelta delta = ReverseDeltas[dir];
	DeltaStep dr = delta.dr;
	DeltaStep dc = delta.dc;

	while (true) {
		next_pos.r += dr;
		next_pos.c += dc;

		if (!in_range(self, &next_pos)) {
			return false;
		}

		CellValue next_v = matrix_get_cell(self, next_pos.r, next_pos.c);

		if (next_v != VALUE_EMPTY) {
			notZeroCell->pos = next_pos;
			notZeroCell->v = next_v;
			return true;
		}
	}
}

/**
 * @brief 沿指定方向处理单行或单列，完成压缩与合并，并累计该组得分
 * @param self 棋盘矩阵指针（会被原地修改）
 * @param pos  该组起点坐标（最靠近移动目标的一端）
 * @param dir  移动方向
 * @return GroupResult 记录该组是否发生移动以及合并得分
 * @note 合并后不会继续参与本次移动的后续合并
 */
static GroupResult move_group(Matrix* self, const Position* pos, const Direction dir) {
	GroupResult result = {
		.moved = false,
		.score = 0
	};

	Position p = *pos;

	MoveDelta delta = ReverseDeltas[dir];
	DeltaStep dr = delta.dr;
	DeltaStep dc = delta.dc;

	while (in_range(self, &p)) {
		Cell next_cell;

		if (!next_not_zero_cell(self, &p, dir, &next_cell)) {
			break;
		}

		CellValue v = matrix_get_cell(self, p.r, p.c);

		if (v == VALUE_EMPTY) {
			matrix_set_cell(self, p.r, p.c, next_cell.v);
			matrix_set_cell(self, next_cell.pos.r, next_cell.pos.c, v);

			result.moved = true;
			continue;
		}
		else if (v == next_cell.v) {
			CellValue merged = v + 1; //幂次加一等于翻倍
			matrix_set_cell(self, p.r, p.c, merged);
			matrix_set_cell(self, next_cell.pos.r, next_cell.pos.c, VALUE_EMPTY);

			result.moved = true;
			result.score += SCORE_BASE << merged;
		}

		p.r += dr;
		p.c += dc;
	}

	return result;
}

/**
 * @brief 根据移动方向与行/列索引，计算该组扫描的起点坐标
 * @param self 棋盘矩阵指针
 * @param dir  移动方向
 * @param idx  组的索引：UP/DOWN 时为列号，LEFT/RIGHT 时为行号
 * @return Position 该组最靠近移动目标一端的起始坐标
 */
static inline Position get_start_position(const Matrix* self, const Direction dir, PositionIndexType idx) {
	switch (dir) {
	case UP:    return (Position) { .r = 0, .c = idx };
	case DOWN:  return (Position) { .r = (PositionIndexType)(matrix_get_rows(self) - 1), .c = idx };
	case LEFT:  return (Position) { .r = idx, .c = 0 };
	case RIGHT: return (Position) { .r = idx, .c = (PositionIndexType)(matrix_get_cols(self) - 1) };
	}
}

/**
 * @brief 执行一次完整的棋盘移动：遍历所有行或列，调用 move_group 并汇总结果
 * @param self 棋盘矩阵指针（会被原地修改）
 * @param dir  移动方向
 * @return MoveResult 本次是否发生移动或合并以及本次新增得分
 * @note 公开入口，调用方需保证 self 非空且 dir 为合法方向
 */
MoveResult move_logic(Matrix* self, const Direction dir) {
	MoveResult move_result = {
		.moved = false, .score = 0
	};

	PositionValueType limit = (dir == UP || dir == DOWN) ? matrix_get_cols(self) : matrix_get_rows(self);

	for (PositionValueType idx = 0;idx < limit;idx++) {
		Position start_pos = get_start_position(self, dir, idx);
		GroupResult group_result = move_group(self, &start_pos, dir);

		if (group_result.moved) {
			move_result.moved = true;
			move_result.score += group_result.score;
		}
	}

	return move_result;
}
