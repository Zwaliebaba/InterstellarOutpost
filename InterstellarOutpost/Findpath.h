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

extern BOOL blockingTile(UDWORD x, UDWORD y, UDWORD mask);

extern void FindPath(SDWORD StartX, SDWORD StartY, SDWORD DestinationX, SDWORD DestinationY, MOVE_CONTROL* MoveData, uint8_t Mask);
extern SDWORD WallHug(PATH_POINT* WallPoints, int8_t DirectionAdjustment, SDWORD StartX, SDWORD StartY, SDWORD EndX, SDWORD EndY, SDWORD Direction,
                      uint8_t Mask);
extern BOOL LineOfSight(SDWORD StartX, SDWORD StartY, SDWORD EndX, SDWORD EndY, uint8_t Mask);
extern BOOL MovementUpdate(BASE_OBJECT* Obj, MOVE_CONTROL* MoveData);
extern BOOL NewMovementUpdate(BASE_OBJECT* Obj, MOVE_CONTROL* MoveData);
/* Turn towards a target */
extern void TurnToTarget(BASE_OBJECT* Obj, MOVE_CONTROL* MoveData, UDWORD tarX, UDWORD tarY);
/* Return the difference in directions */
extern UDWORD dirDiff(SDWORD start, SDWORD end);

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
