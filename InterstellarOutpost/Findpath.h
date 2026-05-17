#pragma once

#include "base.h"
#include "MoveDef.h"

#define MAXMOVES			50
#define WALLHUGSIZE			150

#define PIXELMOVEMENT		0x80000000
#define PIXELMOVEMASK		0x7FFFFFFF
#define BLOCKMOVEMENT		0x00000000

#define MOVEINACTIVE		0
#define MOVENAVIGATE		1
#define MOVETURN			2
#define MOVEPAUSE			3
#define MOVEPOINTTOPOINT	4
#define MOVETURNSTOP		5
#define MOVETURNTOTARGET	6
#define MOVEROUTE			7
#define MOVEHOVER			8
#define MOVEDRIVE			9
#define MOVEDRIVEFOLLOW		10
#define MOVEWAITROUTE		11
#define MOVESHUFFLE			12
#define MOVEROUTESHUFFLE	13

bool blockingTile(uint32_t x, uint32_t y, uint32_t mask);

void FindPath(int32_t StartX, int32_t StartY, int32_t DestinationX, int32_t DestinationY, MOVE_CONTROL* MoveData, uint8_t Mask);
int32_t WallHug(PATH_POINT* WallPoints, int8_t DirectionAdjustment, int32_t StartX, int32_t StartY, int32_t EndX, int32_t EndY, int32_t Direction,
                      uint8_t Mask);
bool LineOfSight(int32_t StartX, int32_t StartY, int32_t EndX, int32_t EndY, uint8_t Mask);
bool MovementUpdate(BASE_OBJECT* Obj, MOVE_CONTROL* MoveData);
bool NewMovementUpdate(BASE_OBJECT* Obj, MOVE_CONTROL* MoveData);
/* Turn towards a target */
void TurnToTarget(BASE_OBJECT* Obj, MOVE_CONTROL* MoveData, uint32_t tarX, uint32_t tarY);
/* Return the difference in directions */
uint32_t dirDiff(int32_t start, int32_t end);

#define POS	0
#define NEG 1
#define NIL 2
#define COMPASS_POINTS 8

#define NORTH		0
#define NORTHEAST	1
#define EAST		2
#define SOUTHEAST	3
#define SOUTH		4
#define SOUTHWEST	5
#define WEST		6
#define NORTHWEST	7
