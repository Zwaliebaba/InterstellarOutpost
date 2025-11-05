#include "pch.h"
#include "AdvVis.h"
#include "Base.h"
#include "Component.h"
#include "Display3d.h"
#include "GTime.h"
#include "HCI.h"
#include "Map.h"

#define FADE_IN_TIME	(GAME_TICKS_PER_SEC/10)
#define	START_DIVIDE	(8)

UDWORD avConsidered;
UDWORD avCalculated;
UDWORD avIgnored;

BOOL bRevealActive = FALSE;

void avInformOfChange(SDWORD x, SDWORD y);
void avUpdateTiles(void);
void processAVTile(UDWORD x, UDWORD y);
UDWORD avGetObjLightLevel(BASE_OBJECT* psObj, UDWORD origLevel);
void avGetStats(UDWORD* considered, UDWORD* ignored, UDWORD* calculated);

void avSetStatus(BOOL var) { bRevealActive = var; }

void avInformOfChange(SDWORD x, SDWORD y)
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
    /* tile is on grid - so initiate fade up */
      psTile->level = 0;
    else
    {
      /* tile is off the gird, so force to maximum and finish */
      psTile->level = psTile->illumination;
      psTile->bMaxed = TRUE;
    }
  }
}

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
  if (endX > static_cast<SDWORD>(mapWidth - 1))
    endX = static_cast<SDWORD>(mapWidth - 1);
  if (endY > static_cast<SDWORD>(mapHeight - 1))
    endY = static_cast<SDWORD>(mapHeight - 1);

  /* Go through the grid */
  for (UDWORD i = startY; i < static_cast<UDWORD>(endY); i++)
    for (UDWORD j = startX; j < static_cast<UDWORD>(endX); j++)
      processAVTile(j, i);

  avConsidered = (visibleXTiles * visibleYTiles);
}

void processAVTile(UDWORD x, UDWORD y)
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
    psTile->level = static_cast<uint8_t>(newLevel);
}

UDWORD avGetObjLightLevel(BASE_OBJECT* psObj, UDWORD origLevel)
{

  FRACT div = MAKEFRACT(psObj->visible[selectedPlayer]) / 255;
  UDWORD lowest = origLevel / START_DIVIDE;
  UDWORD newLevel = static_cast<UDWORD>(div * origLevel);
  if (newLevel < lowest)
    newLevel = lowest;
  return (newLevel);
}

void avGetStats(UDWORD* considered, UDWORD* ignored, UDWORD* calculated)
{
  *considered = avConsidered;
  *ignored = avIgnored;
  *calculated = avCalculated;
}

BOOL getRevealStatus(void) { return (bRevealActive); }

void setRevealStatus(BOOL val) { bRevealActive = val; }

void preProcessVisibility(void)
{
  for (UDWORD i = 0; i < mapWidth; i++)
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
