#pragma once

#include "Base.h"
#include "MoveDef.h"

// limit the number of iterations for astar
#define FPATH_MAX_ROUTE_INIT	400
extern int32_t astarMaxRoute;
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
bool fpathInitialize(void);

// update the findpath system each frame
void fpathUpdate(void);

// access functions for the loop limit
void fpathSetMaxRoute(int32_t max);
int32_t fpathGetMaxRoute(void);

// Find a route for an object to a location
FPATH_RETVAL fpathRoute(BASE_OBJECT* psObj, MOVE_CONTROL* psMoveCntl, int32_t targetX, int32_t targetY);

extern bool (*fpathBlockingTile)(int32_t x, int32_t y);

// Check if the map tile at a location blocks a droid
bool fpathGroundBlockingTile(int32_t x, int32_t y);
bool fpathHoverBlockingTile(int32_t x, int32_t y);
bool fpathLiftBlockingTile(int32_t x, int32_t y);
bool fpathLiftSlideBlockingTile(int32_t x, int32_t y);

/* set the correct blocking tile function */
void fpathSetBlockingTile(uint8_t ubPropulsionType);

/* set pointer for current fpath object - GJ hack */
void fpathSetCurrentObject(BASE_OBJECT* psDroid);

/* set direct path to position */
void fpathSetDirectRoute(BASE_OBJECT* psObj, int32_t targetX, int32_t targetY);
