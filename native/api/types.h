#ifndef TYPES_H
#define TYPES_H

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/**
 * @file types.h
 * @brief 棋盘坐标、格子值、移动增量及移动结果的基础类型定义。
*/

/** 给行列索引起一个专门类型名，方便以后扩展，这个只表示行或列的索引类型 */
typedef int8_t PositionIndexType;

/** 表示行数或列数的类型 */
typedef uint8_t PositionValueType;

/** 值的幂次类型 */
typedef uint8_t CellValue;

/** @brief 移动得分和累计总分的无符号整数类型。 */
typedef uint32_t ScoreType;

/** 移动方向枚举 */
typedef enum Direction {
	/** 向上 */
	UP, 
	/** 向下 */
	DOWN, 
	/** 向左 */
	LEFT, 
	/** 向右 */
	RIGHT
} Direction;

/**
 * @brief 调用方生成新数字时可选择的两种格子幂次。
 * @note TILE_2 对应实际数字 2，TILE_4 对应实际数字 4。
 */
typedef enum Tile {
	/** 表示格子值为 2 */
	TILE_2=1,
	/** 表示格子值为 4 */
	TILE_4=2
} Tile;

/**
 * @brief 单步坐标增量。
 * @note 只允许使用 -1、0、1 三个枚举值，分别表示索引减一、不变、加一。
 */
typedef enum DeltaStep {
	DELTA_MINUS = -1,
	DELTA_ZERO = 0,
	DELTA_PLUS = 1
}DeltaStep;

/** @brief 一个移动方向对应的行、列扫描增量。 */
typedef struct MoveDelta {
	DeltaStep dr; /**< 行索引增量。 */
	DeltaStep dc; /**< 列索引增量。 */
}MoveDelta;

/** 行列坐标，如(0,4)是第一行第四列，棋盘最大为16*16，对应就是r=15,c=15 */
typedef struct Position {
	PositionIndexType r;
	PositionIndexType c;
}Position;

/** 格子对象，包含坐标和值（幂次）；当 v=0 时表示该格子的值为空 */
typedef struct Cell{
	Position pos;
	CellValue v;
} Cell;

/**
 * 移动结果对象，一个记录是否移动，一个记录此次移动得分，不移动或无法移动以及移动后不合并为0分
 * GroupResult 是每一组（单行或单列的移动结果）
 * MoveResult 是每一次移动
 */
typedef struct Result{
	bool moved;
	ScoreType score;
}GroupResult, MoveResult;

#endif //TYPES_H
