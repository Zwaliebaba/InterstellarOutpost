#include "pch.h"
#include "Texture.h"
#include "display3Ddef.h"
#include "tex.h"

// Terrain DDS atlas: 576x640 = 9 columns x 10 rows of 64x64 tiles in a single page.
#define TILES_PER_ROW 9

TILE_TEX_INFO tileTexInfo[MAX_TILES];

UDWORD getTileXIndex(UDWORD tileNumber)
{
  return tileNumber % TILES_PER_ROW;
}

UDWORD getTileYIndex(UDWORD tileNumber)
{
  return tileNumber / TILES_PER_ROW;
}

void buildTileIndexes(void)
{
  // texPage is overridden by the DDS loader after this call.
  for (UDWORD i = 0; i < MAX_TILES; i++)
  {
    tileTexInfo[i].xOffset = getTileXIndex(i);
    tileTexInfo[i].yOffset = getTileYIndex(i);
    tileTexInfo[i].texPage = 0;
  }
}

/* Radar colours are derived from the DDS atlas by the caller; stub preserved for call sites. */
BOOL getTileRadarColours(void)
{
  return TRUE;
}

/* Tile textures are owned by the DDS resource system; nothing to free here. */
void freeTileTextures(void)
{
}
