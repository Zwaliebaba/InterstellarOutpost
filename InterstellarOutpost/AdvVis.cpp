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

uint32_t avConsidered;
uint32_t avCalculated;
uint32_t avIgnored;

bool bRevealActive = false;

void avInformOfChange(int32_t x, int32_t y);
void avUpdateTiles(void);
void processAVTile(uint32_t x, uint32_t y);
uint32_t avGetObjLightLevel(BASE_OBJECT* psObj, uint32_t origLevel);
void avGetStats(uint32_t* considered, uint32_t* ignored, uint32_t* calculated);

void avSetStatus(bool var) { bRevealActive = var; }

void avInformOfChange(int32_t x, int32_t y)
{
  MAPTILE* psTile = mapTile(x, y);
  if (psTile->level == UINT8_MAX)
  {
    int32_t lowerX = g_player.p.x / TILE_UNITS;
    int32_t upperX = lowerX + visibleXTiles;
    int32_t lowerY = g_player.p.z / TILE_UNITS;
    int32_t upperY = lowerY + visibleYTiles;
    if (lowerX < 0)
      lowerX = 0;
    if (lowerY < 0)
      lowerY = 0;
    if (x > lowerX && x < upperX && y > lowerY && y < upperY)
    /* tile is on grid - so initiate fade up */
      psTile->level = 0;
    else
    {
      /* tile is off the gird, so force to maximum and finish */
      psTile->level = psTile->illumination;
      psTile->bMaxed = true;
    }
  }
}

void avUpdateTiles(void)
{
  int32_t startX, startY;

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
  int32_t endX = startX + visibleXTiles;
  int32_t endY = startY + visibleYTiles;

  /* Clip, as we may be off map */
  if (startX < 0)
    startX = 0;
  if (startY < 0)
    startY = 0;
  if (endX > static_cast<int32_t>(mapWidth - 1))
    endX = static_cast<int32_t>(mapWidth - 1);
  if (endY > static_cast<int32_t>(mapHeight - 1))
    endY = static_cast<int32_t>(mapHeight - 1);

  /* Go through the grid */
  for (uint32_t i = startY; i < static_cast<uint32_t>(endY); i++)
    for (uint32_t j = startX; j < static_cast<uint32_t>(endX); j++)
      processAVTile(j, i);

  avConsidered = (visibleXTiles * visibleYTiles);
}

void processAVTile(uint32_t x, uint32_t y)
{

  MAPTILE* psTile = mapTile(x, y);
  if (psTile->level == UINT8_MAX || psTile->bMaxed)
    return;

  FRACT time = (MAKEFRACT(frameTime) / GAME_TICKS_PER_SEC);
  uint32_t newLevel = MAKEINT(psTile->level + (time * FADE_IN_TIME));
  if (newLevel >= psTile->illumination)
  {
    psTile->level = psTile->illumination;
    psTile->bMaxed = true;
  }
  else
    psTile->level = static_cast<uint8_t>(newLevel);
}

uint32_t avGetObjLightLevel(BASE_OBJECT* psObj, uint32_t origLevel)
{

  FRACT div = MAKEFRACT(psObj->visible[selectedPlayer]) / 255;
  uint32_t lowest = origLevel / START_DIVIDE;
  uint32_t newLevel = static_cast<uint32_t>(div * origLevel);
  if (newLevel < lowest)
    newLevel = lowest;
  return (newLevel);
}

void avGetStats(uint32_t* considered, uint32_t* ignored, uint32_t* calculated)
{
  *considered = avConsidered;
  *ignored = avIgnored;
  *calculated = avCalculated;
}

bool getRevealStatus(void) { return (bRevealActive); }

void setRevealStatus(bool val) { bRevealActive = val; }

void preProcessVisibility(void)
{
  for (uint32_t i = 0; i < mapWidth; i++)
    for (uint32_t j = 0; j < mapHeight; j++)
    {
      MAPTILE* psTile = mapTile(i, j);
      if (TEST_TILE_VISIBLE(selectedPlayer, psTile))
      {
        psTile->bMaxed = true;
        psTile->level = psTile->illumination;
      }
      else
      {
        psTile->level = UINT8_MAX;
        psTile->bMaxed = false;
      }
    }
}
