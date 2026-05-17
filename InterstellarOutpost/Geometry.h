#pragma once

#include "DroidDef.h"
#include "FeatureDef.h"
#include "StructureDef.h"

#define SIZE_SINE_TABLE		100
#define AMPLITUDE_HEIGHT	100
#define	pi 3.141592657
#define deg pi/SIZE_SINE_TABLE
#define RESTRICT_iV_ANGLE(x)		((x) & (iV_RMULTP - 1))

struct TRI
{
  POINT coords[3];
};

struct QUAD
{
  POINT coords[4];
};

void processImpact(uint32_t worldX, uint32_t worldY, uint8_t severity, uint32_t tilesAcross);
uint32_t getTileOwner(uint32_t x, uint32_t y);
BASE_OBJECT* getTileOccupier(uint32_t x, uint32_t y);
STRUCTURE* getTileStructure(uint32_t x, uint32_t y);
FEATURE* getTileFeature(uint32_t x, uint32_t y);

void baseObjScreenCoords(BASE_OBJECT* baseObj, iPoint* pt);
void WorldPointToScreen(iPoint* worldPt, iPoint* screenPt);
uint32_t adjustDirection(int32_t present, int32_t difference);
int32_t calcDirection(uint32_t x0, uint32_t y0, uint32_t x1, uint32_t y1);
void initBulletTable(void);
int inQuad(POINT* pt, QUAD* quad);
DROID* getNearestDroid(uint32_t x, uint32_t y, bool bSelected);

extern uint8_t sineHeightTable[SIZE_SINE_TABLE];
bool droidOnScreen(DROID* psDroid, int32_t tolerance);

#define BOTLEFT		11
#define BOTRIGHT	21
#define TOPLEFT		31
#define TOPRIGHT	41
#define MAX_TILE_DAMAGE	255
#define CRATER_SMALL	3
#define CRATER_MEDIUM	5
#define CRATER_LARGE	7

/* Return a signed difference in direction : a - b
 * result is 180 .. -180
 */
int32_t directionDiff(int32_t a, int32_t b);
uint32_t dirtySqrt(int32_t x1, int32_t y1, int32_t x2, int32_t y2);

