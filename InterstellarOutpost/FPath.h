#pragma once

#include "Base.h"
#include "MoveDef.h"

// limit the number of iterations for astar
#define FPATH_MAX_ROUTE_INIT	400
extern SDWORD astarMaxRoute;
#  ifdef _DEBUG
#    define FPATH_LOOP_LIMIT	(astarMaxRoute / 2)
#  else
#    define FPATH_LOOP_LIMIT	astarMaxRoute
#  endif

// return values for routing
using FPATH_RETVAL = enum _fpath_retval
{
  FPR_OK,				// found a route
  FPR_FAILED,			// failed to find a route
  FPR_WAIT,			// route was too long to calculate this frame
  // routing will continue on succeeding frames
  FPR_RESCHEDULE,		// didn't try to route because too much time has been
  // spent routing this frame
};

// initialise the findpath module
BOOL fpathInitialize(void);

// update the findpath system each frame
void fpathUpdate(void);

// access functions for the loop limit
void fpathSetMaxRoute(SDWORD max);
SDWORD fpathGetMaxRoute(void);

// Find a route for an object to a location
FPATH_RETVAL fpathRoute(BASE_OBJECT* psObj, MOVE_CONTROL* psMoveCntl, SDWORD targetX, SDWORD targetY);

extern BOOL (*fpathBlockingTile)(SDWORD x, SDWORD y);

// Check if the map tile at a location blocks a droid
BOOL fpathGroundBlockingTile(SDWORD x, SDWORD y);
BOOL fpathHoverBlockingTile(SDWORD x, SDWORD y);
BOOL fpathLiftBlockingTile(SDWORD x, SDWORD y);
BOOL fpathLiftSlideBlockingTile(SDWORD x, SDWORD y);

/* set the correct blocking tile function */
void fpathSetBlockingTile(uint8_t ubPropulsionType);

/* set pointer for current fpath object - GJ hack */
void fpathSetCurrentObject(BASE_OBJECT* psDroid);

/* set direct path to position */
void fpathSetDirectRoute(BASE_OBJECT* psObj, SDWORD targetX, SDWORD targetY);
