#include "pch.h"
#include "AdvVis.h"
#include "BaseObj.h"
#include "Display3d.h"
#include "GTime.h"
#include "HCI.h"
#include "Map.h"
#include "frame.h"

/* This uses oodles of memory and so can only be done on the PC */

// ------------------------------------------------------------------------------------
#define FADE_IN_TIME	(GAME_TICKS_PER_SEC/10)
#define	START_DIVIDE	(8)

UDWORD avConsidered;
UDWORD avCalculated;
UDWORD avIgnored;

// ------------------------------------------------------------------------------------
/*
#ifdef ALEXM
static	bRevealActive = TRUE;
#else
static	bRevealActive = FALSE;
#endif
*/
BOOL bRevealActive = FALSE;
// ------------------------------------------------------------------------------------
void avInformOfChange(SDWORD x, SDWORD y);
void avUpdateTiles(void);
void processAVTile(UDWORD x, UDWORD y);
UDWORD avGetObjLightLevel(const BASE_OBJECT* psObj, UDWORD origLevel);
void avGetStats(UDWORD* considered, UDWORD* ignored, UDWORD* calculated);

// ------------------------------------------------------------------------------------
void avSetStatus(const BOOL var) { bRevealActive = var; }

void avInformOfChange(const SDWORD x, const SDWORD y)
{
  MAPTILE* psTile = mapTile(x, y);
  if (psTile->level == UBYTE_MAX)
  {
    SDWORD lowerX = g_player.p.x / TILE_UNITS;
    SDWORD upperX = lowerX + visibleXTiles;
    SDWORD lowerY = g_player.p.z / TILE_UNITS;
    SDWORD upperY = lowerY + visibleYTiles;
    if (lowerX < 0)
      lowerX = 0;
    if (lowerY < 0)
      lowerY = 0;
    if (x > lowerX AND x < upperX AND y > lowerY AND y < upperY)
    {
      /* tile is on grid - so initiate fade up */
      psTile->level = 0;
    }
    else
    {
      /* tile is off the gird, so force to maximum and finish */
      psTile->level = psTile->illumination;
      psTile->bMaxed = TRUE;
    }
  }
  else {}
}

// ------------------------------------------------------------------------------------
void avUpdateTiles(void)
{
  SDWORD startX, startY;

  /* Clear stats */
  avConsidered = 0;
  avCalculated = 0;
  avIgnored = 0;

  /* Only process the ones on the grid. Find top left */
  if (g_player.p.x >= 0)
    startX = g_player.p.x / TILE_UNITS;
  else
    startX = 0;
  if (g_player.p.z >= 0)
    startY = g_player.p.z / TILE_UNITS;
  else
    startY = 0;

  /* Find bottom right */
  SDWORD endX = startX + visibleXTiles;
  SDWORD endY = startY + visibleYTiles;

  /* Clip, as we may be off map */
  if (startX < 0)
    startX = 0;
  if (startY < 0)
    startY = 0;
  if (endX > (SDWORD)(mapWidth - 1))
    endX = (SDWORD)(mapWidth - 1);
  if (endY > (SDWORD)(mapHeight - 1))
    endY = (SDWORD)(mapHeight - 1);

  /* Go through the grid */
  for (UDWORD i = startY; i < (UDWORD)endY; i++)
  {
    for (UDWORD j = startX; j < (UDWORD)endX; j++)
      processAVTile(j, i);
  }

  avConsidered = (visibleXTiles * visibleYTiles);
}

// ------------------------------------------------------------------------------------
void processAVTile(const UDWORD x, const UDWORD y)
{
  MAPTILE* psTile = mapTile(x, y);
  if (psTile->level == UBYTE_MAX OR psTile->bMaxed)
    return;

  FRACT time = (MAKEFRACT(frameTime) / GAME_TICKS_PER_SEC);
  UDWORD newLevel = MAKEINT(psTile->level + (time * FADE_IN_TIME));
  if (newLevel >= psTile->illumination)
  {
    psTile->level = psTile->illumination;
    psTile->bMaxed = TRUE;
  }
  else
    psTile->level = (UBYTE)newLevel;
}

// ------------------------------------------------------------------------------------
UDWORD avGetObjLightLevel(const BASE_OBJECT* psObj, const UDWORD origLevel)
{
  FRACT div = MAKEFRACT(psObj->visible[selectedPlayer]) / 255;
  UDWORD lowest = origLevel / START_DIVIDE;
  UDWORD newLevel = (UDWORD)(div * origLevel);
  if (newLevel < lowest)
    newLevel = lowest;
  return (newLevel);
}

// ------------------------------------------------------------------------------------
void avGetStats(UDWORD* considered, UDWORD* ignored, UDWORD* calculated)
{
  *considered = avConsidered;
  *ignored = avIgnored;
  *calculated = avCalculated;
}

// ------------------------------------------------------------------------------------
BOOL getRevealStatus(void) { return (bRevealActive); }

// ------------------------------------------------------------------------------------
void setRevealStatus(const BOOL val) { bRevealActive = val; }

// ------------------------------------------------------------------------------------
void preProcessVisibility(void)
{
  for (UDWORD i = 0; i < mapWidth; i++)
  {
    for (UDWORD j = 0; j < mapHeight; j++)
    {
      MAPTILE* psTile = mapTile(i, j);
      if (TEST_TILE_VISIBLE(selectedPlayer, psTile))
      {
        psTile->bMaxed = TRUE;
        psTile->level = psTile->illumination;
      }
      else
      {
        psTile->level = UBYTE_MAX;
        psTile->bMaxed = FALSE;
      }
    }
  }
}
