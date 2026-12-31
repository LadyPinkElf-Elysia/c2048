#ifndef TILE_H
#define TILE_H

#include "types.h"
#include "matrix.h"
#include "constants.h"

/**
 * @file tile.h
 * @brief 空格数量查询及按指定空格下标放置新数字的接口。
 */

size_t get_empty_count(const Matrix* self);
bool gen_tile(Matrix* self, size_t idx, Tile cell_value);

#endif //TILE_H
