#pragma once

#include "Map.h"

#define TILE_RAISE	1
#define TILE_LOWER	-1
#define MAX_TILE_HEIGHT 255
#define MIN_TILE_HEIGHT	0

using BUILDCALLBACK = void(*)(uint32_t xPos, uint32_t yPos, void* UserData);

void Edit3DInitVars(void);
bool found3DBuilding(uint32_t* x, uint32_t* y);
bool found3DBuildLocTwo(uint32_t* px1, uint32_t* py1, uint32_t* px2, uint32_t* py2);
void init3DBuilding(BASE_STATS* psStats, BUILDCALLBACK CallBack, void* UserData);
void kill3DBuilding(void);
bool process3DBuilding(void);

void adjustTileHeight(MAPTILE* psTile, int32_t adjust);
void raiseTile(uint32_t tile3dX, uint32_t tile3dY);
void lowerTile(uint32_t tile3dX, uint32_t tile3dY);
bool inHighlight(uint32_t realX, uint32_t realY);

struct HIGHLIGHT
{
  uint16_t xTL, yTL;		// Top left of box to highlight
  uint16_t xBR, yBR;		// Bottom right of box to highlight
};

extern HIGHLIGHT buildSite;

#define BUILD3D_NONE		99
#define BUILD3D_POS			100
#define BUILD3D_FINISHED	101
#define BUILD3D_VALID		102

struct BUILDDETAILS
{
  BUILDCALLBACK CallBack;
  void* UserData;  //this holds the OBJECT_POSITION pointer for a Deliv Point
  uint32_t x, y;
  uint32_t width, height;
  BASE_STATS* psStats;
};

extern BUILDDETAILS sBuildDetails;

extern uint32_t buildState;
extern uint32_t temp;

/*returns true if the build state is not equal to BUILD3D_NONE*/
bool tryingToGetLocation();
