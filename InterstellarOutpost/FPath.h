#pragma once

#include "Base.h"
#include "MoveDef.h"

// limit the number of iterations for astar
#define FPATH_MAX_ROUTE_INIT	400
#ifdef _WIN32
extern SDWORD astarMaxRoute;
#  ifdef _DEBUG
#    define FPATH_LOOP_LIMIT	(astarMaxRoute / 2)
#  else
#    define FPATH_LOOP_LIMIT	astarMaxRoute
#  endif
#else
#  define FPATH_LOOP_LIMIT	100
#endif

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
extern BOOL fpathInitialize(void);

// update the findpath system each frame
extern void fpathUpdate(void);

// access functions for the loop limit
extern void fpathSetMaxRoute(SDWORD max);
extern SDWORD fpathGetMaxRoute(void);

// Find a route for an object to a location
extern FPATH_RETVAL fpathRoute(BASE_OBJECT* psObj, MOVE_CONTROL* psMoveCntl, SDWORD targetX, SDWORD targetY);

extern BOOL (*fpathBlockingTile)(SDWORD x, SDWORD y);

// Check if the map tile at a location blocks a droid
extern BOOL fpathGroundBlockingTile(SDWORD x, SDWORD y);
extern BOOL fpathHoverBlockingTile(SDWORD x, SDWORD y);
extern BOOL fpathLiftBlockingTile(SDWORD x, SDWORD y);
extern BOOL fpathLiftSlideBlockingTile(SDWORD x, SDWORD y);

/* set the correct blocking tile function */
extern void fpathSetBlockingTile(uint8_t ubPropulsionType);

/* set pointer for current fpath object - GJ hack */
extern void fpathSetCurrentObject(BASE_OBJECT* psDroid);

/* set direct path to position */
extern void fpathSetDirectRoute(BASE_OBJECT* psObj, SDWORD targetX, SDWORD targetY);
