#include "pch.h"
#include "Edit3D.h"
#include "Display.h"
#include "Display3D.h"
#include "HCI.h"
#include "Map.h"
#include "Objects.h"

/*
Definition of a tile to highlight - presently more than is required
but means that we can highlight any individual tile in future. An
x coordinate that is greater than mapWidth implies that the highlight 
is invalid (not currently being used) 
*/

uint32_t buildState = BUILD3D_NONE;
BUILDDETAILS sBuildDetails;
HIGHLIGHT buildSite;

// Initialisation function for statis & globals in this module.
//
void Edit3DInitVars(void) { buildState = BUILD3D_NONE; }

/* Raises a tile by a #defined height */
void raiseTile(uint32_t tile3dX, uint32_t tile3dY)
{
  MAPTILE* psTile;

  psTile = mapTile(tile3dX, tile3dY);
  adjustTileHeight(psTile,TILE_RAISE);

  psTile = mapTile(tile3dX + 1, tile3dY);
  adjustTileHeight(psTile,TILE_RAISE);

  psTile = mapTile(tile3dX + 1, tile3dY + 1);
  adjustTileHeight(psTile,TILE_RAISE);

  psTile = mapTile(tile3dX, tile3dY + 1);
  adjustTileHeight(psTile,TILE_RAISE);
}

/* Lowers a tile by a #defined height */
void lowerTile(uint32_t tile3dX, uint32_t tile3dY)
{
  MAPTILE* psTile;

  psTile = mapTile(tile3dX, tile3dY);
  adjustTileHeight(psTile,TILE_LOWER);

  psTile = mapTile(tile3dX + 1, tile3dY);
  adjustTileHeight(psTile,TILE_LOWER);

  psTile = mapTile(tile3dX + 1, tile3dY + 1);
  adjustTileHeight(psTile,TILE_LOWER);

  psTile = mapTile(tile3dX, tile3dY + 1);
  adjustTileHeight(psTile,TILE_LOWER);
}

/* Ensures any adjustment to tile elevation is within allowed ranges */
void adjustTileHeight(MAPTILE* psTile, int32_t adjust)
{
  int32_t newHeight;

  newHeight = psTile->height + adjust;
  if (newHeight >= MIN_TILE_HEIGHT && newHeight <= MAX_TILE_HEIGHT)
    psTile->height = static_cast<unsigned char>(newHeight);
}

bool inHighlight(uint32_t realX, uint32_t realY)
{
  bool retVal = false;

  if (realX >= buildSite.xTL && realX <= buildSite.xBR)
    if (realY >= buildSite.yTL && realY <= buildSite.yBR)
      retVal = true;

  return (retVal);
}

void init3DBuilding(BASE_STATS* psStats, BUILDCALLBACK CallBack, void* UserData)
{
  buildState = BUILD3D_POS;

  sBuildDetails.CallBack = CallBack;
  sBuildDetails.UserData = UserData;
  sBuildDetails.x = mouseTileX;
  sBuildDetails.y = mouseTileY;

  if (psStats->ref >= REF_STRUCTURE_START && psStats->ref < (REF_STRUCTURE_START + REF_RANGE))
  {
    sBuildDetails.width = ((STRUCTURE_STATS*)psStats)->baseWidth;
    sBuildDetails.height = ((STRUCTURE_STATS*)psStats)->baseBreadth;
    sBuildDetails.psStats = psStats;

    // hack to increase the size of repair facilities
    if (((STRUCTURE_STATS*)psStats)->type == REF_REPAIR_FACILITY)
    {
      sBuildDetails.width += 2;
      sBuildDetails.height += 2;
    }
  }
  else if (psStats->ref >= REF_FEATURE_START && psStats->ref < (REF_FEATURE_START + REF_RANGE))
  {
    sBuildDetails.width = ((FEATURE_STATS*)psStats)->baseWidth;
    sBuildDetails.height = ((FEATURE_STATS*)psStats)->baseBreadth;
    sBuildDetails.psStats = psStats;
  }
  else /*if (psStats->ref >= REF_TEMPLATE_START &&
			 psStats->ref < (REF_TEMPLATE_START + REF_RANGE))*/
  {
    sBuildDetails.width = 1;
    sBuildDetails.height = 1;
    sBuildDetails.psStats = psStats;
  }
}

void kill3DBuilding(void)
{
  CancelDeliveryRepos();
  //cancel the drag boxes
  dragBox3D.status = DRAG_INACTIVE;
  wallDrag.status = DRAG_INACTIVE;
  buildState = BUILD3D_NONE;
}

// Call once per frame to handle structure positioning and callbacks.
//
bool process3DBuilding(void)
{
  uint32_t bX, bY;

  //if not trying to build ignore
  if (buildState == BUILD3D_NONE)
    return true;

  if (buildState != BUILD3D_FINISHED)// && buildState != BUILD3D_NONE)
  {
    bX = mouseTileX;
    bY = mouseTileY;
    // lovely hack to make the repair facility 3x3 - need to offset the position by 1
    if (((STRUCTURE_STATS*)sBuildDetails.psStats)->type == REF_REPAIR_FACILITY)
    {
      bX += 1;
      bY += 1;
    }

    if (validLocation(sBuildDetails.psStats, bX, bY, selectedPlayer, true))
      buildState = BUILD3D_VALID;
    else
      buildState = BUILD3D_POS;
  }

  /* Need to update the building locations if we're building */
  bX = mouseTileX;
  bY = mouseTileY;

  if (mouseTileX < 2)
    bX = 2;
  else
    bX = mouseTileX;
  if (mouseTileX > static_cast<int32_t>(mapWidth - 3))
    bX = mapWidth - 3;
  else
    bX = mouseTileX;

  if (mouseTileY < 2)
    bY = 2;
  else
    bY = mouseTileY;
  if (mouseTileY > static_cast<int32_t>(mapHeight - 3))
    bY = mapHeight - 3;
  else
    bY = mouseTileY;

  sBuildDetails.x = buildSite.xTL = static_cast<uint16_t>(bX);
  sBuildDetails.y = buildSite.yTL = static_cast<uint16_t>(bY);
  buildSite.xBR = static_cast<uint16_t>(buildSite.xTL + sBuildDetails.width - 1);
  buildSite.yBR = static_cast<uint16_t>(buildSite.yTL + sBuildDetails.height - 1);

  if ((buildState == BUILD3D_FINISHED) && (sBuildDetails.CallBack != nullptr))
  {
    sBuildDetails.CallBack(sBuildDetails.x, sBuildDetails.y, sBuildDetails.UserData);
    buildState = BUILD3D_NONE;
    return true;
  }

  return false;
}

/* See if a structure location has been found */
bool found3DBuilding(uint32_t* x, uint32_t* y)
{
  if (buildState != BUILD3D_FINISHED)
    return false;

  *x = sBuildDetails.x;
  *y = sBuildDetails.y;

  // lovely hack to make the repair facility 3x3 - need to offset the position by 1
  if (((STRUCTURE_STATS*)sBuildDetails.psStats)->type == REF_REPAIR_FACILITY)
  {
    *x += 1;
    *y += 1;
  }

  buildState = BUILD3D_NONE;

  return true;
}

/* See if a second position for a build has been found */
bool found3DBuildLocTwo(uint32_t* px1, uint32_t* py1, uint32_t* px2, uint32_t* py2)
{
  if ((((STRUCTURE_STATS*)sBuildDetails.psStats)->type != REF_WALL && ((STRUCTURE_STATS*)sBuildDetails.psStats)->type != REF_DEFENSE) || wallDrag.
    status != DRAG_RELEASED)
    return false;

  //whilst we're still looking for a valid location - return FALSE
  if (buildState == BUILD3D_POS)
    return false;

  wallDrag.status = DRAG_INACTIVE;
  *px1 = wallDrag.x1;
  *py1 = wallDrag.y1;
  *px2 = wallDrag.x2;
  *py2 = wallDrag.y2;
  return true;
}

/*returns true if the build state is not equal to BUILD3D_NONE*/
bool tryingToGetLocation()
{
  if (buildState == BUILD3D_NONE)
    return false;
  return true;
}
