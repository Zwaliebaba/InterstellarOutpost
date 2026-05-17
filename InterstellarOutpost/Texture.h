#ifndef _texture_h
#define _texture_h

void freeTileTextures(void);
UDWORD getTileXIndex(UDWORD tileNumber);
UDWORD getTileYIndex(UDWORD tileNumber);
void buildTileIndexes(void);

struct TILE_TEX_INFO
{
  UDWORD xOffset;	// Offset into texture page to left hand edge
  UDWORD yOffset;	// Offset into texture page to top hand edge
  UDWORD texPage;	// Which textpage is the tile in?
};

#define MAX_TILES 100
extern TILE_TEX_INFO tileTexInfo[MAX_TILES];

#endif
