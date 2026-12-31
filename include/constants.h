#ifndef CONSTANTS_H
#define CONSTANTS_H

#include "types.h"

/** @brief 四个方向的反向扫描增量，以 Direction 的值作为数组下标。 */
extern const MoveDelta ReverseDeltas[4];

/** @brief 合并计分的基础值，等于 1；左移合并后的幂次得到所得格子的真实数值。 */
extern const ScoreType SCORE_BASE;

/** @brief 棋盘支持的最大行数。 */
extern const PositionValueType MAX_ROWS;

/** @brief 棋盘支持的最大列数。 */
extern const PositionValueType MAX_COLS;

/** @brief 空格子的幂次值，恒为 0。 */
extern const CellValue VALUE_EMPTY;

#endif //CONSTANTS_H
