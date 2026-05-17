#pragma once

#include "Map.h"

#define TILE_RAISE	1
#define TILE_LOWER	-1
#define MAX_TILE_HEIGHT 255
#define MIN_TILE_HEIGHT	0

using BUILDCALLBACK = void(*)(UDWORD xPos, UDWORD yPos, void* UserData);

void Edit3DInitVars(void);
bool found3DBuilding(UDWORD* x, UDWORD* y);
bool found3DBuildLocTwo(UDWORD* px1, UDWORD* py1, UDWORD* px2, UDWORD* py2);
void init3DBuilding(BASE_STATS* psStats, BUILDCALLBACK CallBack, void* UserData);
void kill3DBuilding(void);
bool process3DBuilding(void);

void adjustTileHeight(MAPTILE* psTile, SDWORD adjust);
void raiseTile(UDWORD tile3dX, UDWORD tile3dY);
void lowerTile(UDWORD tile3dX, UDWORD tile3dY);
bool inHighlight(UDWORD realX, UDWORD realY);

struct HIGHLIGHT
{
  UWORD xTL, yTL;		// Top left of box to highlight
  UWORD xBR, yBR;		// Bottom right of box to highlight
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
  UDWORD x, y;
  UDWORD width, height;
  BASE_STATS* psStats;
};

extern BUILDDETAILS sBuildDetails;

extern UDWORD buildState;
extern UDWORD temp;

/*returns true if the build state is not equal to BUILD3D_NONE*/
bool tryingToGetLocation();
