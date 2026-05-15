#include "pch.h"
#include "Texture.h"
#include "display3Ddef.h"
#include "tex.h"

#define MAX_TERRAIN_PAGES 20

/* How many pages have we loaded (hardware)*/
SDWORD firstTexturePage;
SDWORD numTexturePages;
int pageId[MAX_TERRAIN_PAGES];

/* shouldn't be 100 - forgot where the define is?! */
TILE_TEX_INFO tileTexInfo[MAX_TILES];

UDWORD getTileXIndex(UDWORD tileNumber)
{
  UDWORD texPage = tileNumber / 16;
  UDWORD tileInPage = tileNumber - (texPage * 16);
  UDWORD xIndex = tileInPage % 4;
  return (xIndex);
}

UDWORD getTileYIndex(UDWORD tileNumber)
{
  UDWORD texPage = tileNumber / 16;
  UDWORD tileInPage = tileNumber - (texPage * 16);
  UDWORD yIndex = tileInPage / 4;
  return (yIndex);
}

void buildTileIndexes(void)
{
  for (UDWORD i = 0; i < MAX_TILES; i++)
  {
    tileTexInfo[i].xOffset = getTileXIndex(i);
    tileTexInfo[i].yOffset = getTileYIndex(i);
    tileTexInfo[i].texPage = pageId[(i / 16)];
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
