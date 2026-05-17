#pragma once

// the buffer to store a route in
#define ASTAR_MAXROUTE		50

struct ASTAR_ROUTE
{
  POINT asPos[ASTAR_MAXROUTE];
  int32_t finalX, finalY, numPoints;
};

#define FPATH_NODEINIT		600
#define FPATH_NODEEXT		0

// counters for a-star
extern int32_t astarInner, astarOuter, astarRemove;

// reset the astar counters
void astarResetCounters(void);

// Initialize the findpath routine
bool astarInitialize(void);

// Shutdown the findpath routine
void fpathShutDown(void);

// return codes for astar
enum
{
  ASR_OK,			// found a route
  ASR_FAILED,		// no route
  ASR_PARTIAL,	// routing cannot be finished this frame
  // and should be continued the next frame
  ASR_NEAREST,	// found a partial route to a nearby position
};

// route modes for astar
enum
{
  ASR_NEWROUTE,	// start a new route
  ASR_CONTINUE,	// continue a route that was partially completed the last frame
};

// A* findpath
int32_t fpathAStarRoute(int32_t routeMode, ASTAR_ROUTE* psRoutePoints, int32_t sx, int32_t sy, int32_t fx, int32_t fy);

// Check los between two tiles
bool fpathTileLOS(int32_t x1, int32_t y1, int32_t x2, int32_t y2);
