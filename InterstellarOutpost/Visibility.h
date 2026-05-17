#pragma once

#include "Base.h"
#include "StructureDef.h"

/* Terrain types that could obscure LOS */
#define LOS_MASK	0 /*TER_STONE*/

/* The distance under which visibility is automatic */
#define BASE_VISIBILITY  (5*TILE_UNITS/2)

// initialise the visibility stuff
bool visInitialize(void);

bool visTilesPending(BASE_OBJECT* psObj);

/* Check which tiles can be seen by an object */
void visTilesUpdate(BASE_OBJECT* psObj, bool SpreadLoad);

/* Check whether psViewer can see psTarget
 * psViewer should be an object that has some form of sensor,
 * currently droids and structures.
 * psTarget can be any type of BASE_OBJECT (e.g. a tree).
 */
bool visibleObject(BASE_OBJECT* psViewer, BASE_OBJECT* psTarget);

/* Check whether psViewer can see psTarget.
 * struckBlock controls whether structures block LOS
 */
bool visibleObjectBlock(BASE_OBJECT* psViewer, BASE_OBJECT* psTarget, bool structBlock);

// Do visibility check, but with walls completely blocking LOS.
bool visibleObjWallBlock(BASE_OBJECT* psViewer, BASE_OBJECT* psTarget);

// Find the wall that is blocking LOS to a target (if any)
bool visGetBlockingWall(BASE_OBJECT* psViewer, BASE_OBJECT* psTarget, STRUCTURE** ppsWall);

void processVisibility(BASE_OBJECT* psCurr);

// calculate the power at a given distance from a sensor/ecm
UDWORD visCalcPower(UDWORD x1, UDWORD y1, UDWORD x2, UDWORD y2, UDWORD power, UDWORD range);

// update the visibility reduction
void visUpdateLevel(void);

void setUnderTilesVis(BASE_OBJECT* psObj, UDWORD player);

// sensorrangedisplay.
extern bool bDisplaySensorRange;
void stopSensorDisplay(void);
void startSensorDisplay(void);

// fast test for whether obj2 is in range of obj1
__inline bool visObjInRange(BASE_OBJECT* psObj1, BASE_OBJECT* psObj2, SDWORD range)
{
  SDWORD xdiff, ydiff, distSq, rangeSq;

  xdiff = static_cast<SDWORD>(psObj1->x) - static_cast<SDWORD>(psObj2->x);
  if (xdiff < 0)
    xdiff = -xdiff;
  if (xdiff > range)
    // too far away, reject
    return false;

  ydiff = static_cast<SDWORD>(psObj1->y) - static_cast<SDWORD>(psObj2->y);
  if (ydiff < 0)
    ydiff = -ydiff;
  if (ydiff > range)
    // too far away, reject
    return false;

  distSq = xdiff * xdiff + ydiff * ydiff;
  rangeSq = range * range;
  if (distSq > rangeSq)
    // too far away, reject
    return false;

  return true;
}

