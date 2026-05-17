#pragma once

#include "base.h"

// Number of Objects in each chunk of the grid array
#define MAX_GRID_ARRAY_CHUNK 32

// Objects are stored in an extensible array for each grid
struct GRID_ARRAY
{
  BASE_OBJECT* apsObjects[MAX_GRID_ARRAY_CHUNK];

  struct GRID_ARRAY* psNext;
};

// The number of tiles per grid
#define GRID_SIZE	8

#define GRID_MAXAREA (MAP_MAXAREA/(GRID_SIZE*GRID_SIZE))

// The size of the grid
//#define GRID_WIDTH	(MAP_MAXWIDTH/GRID_SIZE)
//#define GRID_HEIGHT	(MAP_MAXHEIGHT/GRID_SIZE)

// The map grid 
//extern GRID_ARRAY	*apsMapGrid[GRID_WIDTH][GRID_HEIGHT];

// initialise the grid system
bool gridInitialize(void);

// shutdown the grid system
void gridShutDown(void);

//clear the grid of everything on it
void gridClear(void);

// reset the grid system
void gridReset(void);

// add an object to the grid system
void gridAddObject(BASE_OBJECT* psObj);

// move an object within the grid
// oldX,oldY are the old position of the object in world coords
void gridMoveObject(BASE_OBJECT* psObj, int32_t oldX, int32_t oldY);

// remove an object from the grid system
void gridRemoveObject(BASE_OBJECT* psObj);

// compact some of the grid arrays
void gridGarbageCollect(void);

// Display all the grid's an object is a member of
void gridDisplayCoverage(BASE_OBJECT* psObj);

// initialise the grid system to start iterating through units that
// could affect a location (x,y in world coords)
void gridStartIterate(int32_t x, int32_t y);

// get the next object that could affect a location,
// should only be called after gridStartIterate
BASE_OBJECT* gridIterate(void);

