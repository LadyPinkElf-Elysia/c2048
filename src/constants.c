/**
 * @file constants.c
 * @brief 棋盘模块共享的只读常量定义。
 */

#include "../include/constants.h"

/** 从移动方向所指最尾端沿着移动方向相反方向移动的增量 */
const MoveDelta ReverseDeltas[] = {
	[UP] = { .dr = DELTA_PLUS, .dc = DELTA_ZERO },
	[DOWN] = { .dr = DELTA_MINUS, .dc = DELTA_ZERO },
	[LEFT] = { .dr = DELTA_ZERO, .dc = DELTA_PLUS },
	[RIGHT] = { .dr = DELTA_ZERO, .dc = DELTA_MINUS },
};

/** @brief 合并得分的基础值：2 的 0 次方，即 1；左移新幂次后得到所得格子的数值。 */
const ScoreType SCORE_BASE = 1;

/** @brief 棋盘支持的最大行数。 */
const PositionValueType MAX_ROWS = 16;

/** @brief 棋盘支持的最大列数。 */
const PositionValueType MAX_COLS = 16;

/** @brief 空格子的幂次值，恒为 0。 */
const CellValue VALUE_EMPTY=0;
