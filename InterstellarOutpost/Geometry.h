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

void processImpact(UDWORD worldX, UDWORD worldY, uint8_t severity, UDWORD tilesAcross);
UDWORD getTileOwner(UDWORD x, UDWORD y);
BASE_OBJECT* getTileOccupier(UDWORD x, UDWORD y);
STRUCTURE* getTileStructure(UDWORD x, UDWORD y);
FEATURE* getTileFeature(UDWORD x, UDWORD y);

void baseObjScreenCoords(BASE_OBJECT* baseObj, iPoint* pt);
void WorldPointToScreen(iPoint* worldPt, iPoint* screenPt);
UDWORD adjustDirection(SDWORD present, SDWORD difference);
SDWORD calcDirection(UDWORD x0, UDWORD y0, UDWORD x1, UDWORD y1);
void initBulletTable(void);
int inQuad(POINT* pt, QUAD* quad);
DROID* getNearestDroid(UDWORD x, UDWORD y, bool bSelected);

extern uint8_t sineHeightTable[SIZE_SINE_TABLE];
bool droidOnScreen(DROID* psDroid, SDWORD tolerance);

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
SDWORD directionDiff(SDWORD a, SDWORD b);
UDWORD dirtySqrt(SDWORD x1, SDWORD y1, SDWORD x2, SDWORD y2);

