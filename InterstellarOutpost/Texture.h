#ifndef _texture_h
#define _texture_h

void freeTileTextures(void);
uint32_t getTileXIndex(uint32_t tileNumber);
uint32_t getTileYIndex(uint32_t tileNumber);
void buildTileIndexes(void);

struct TILE_TEX_INFO
{
  uint32_t xOffset;	// Offset into texture page to left hand edge
  uint32_t yOffset;	// Offset into texture page to top hand edge
  uint32_t texPage;	// Which textpage is the tile in?
};

#define MAX_TILES 100
extern TILE_TEX_INFO tileTexInfo[MAX_TILES];

#endif
