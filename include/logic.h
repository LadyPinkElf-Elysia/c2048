#ifndef LOGIC_H
#define LOGIC_H

#include "types.h"
#include "matrix.h"
#include "constants.h"

/**
 * @file logic.h
 * @brief 棋盘移动规则逻辑的公开声明。
 */

MoveResult move_logic(Matrix* self, const Direction dir);

#endif //LOGIC_H
