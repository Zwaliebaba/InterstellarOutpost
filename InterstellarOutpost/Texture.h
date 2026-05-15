#ifndef _texture_h
#define _texture_h

extern int getTileRadarColours(void);
extern void freeTileTextures(void);
extern UDWORD getTileXIndex(UDWORD tileNumber);
extern UDWORD getTileYIndex(UDWORD tileNumber);
extern void buildTileIndexes(void);

using TILE_TEX_INFO = struct _tileTexInfo
{
  UDWORD xOffset;	// Offset into texture page to left hand edge
  UDWORD yOffset;	// Offset into texture page to top hand edge
  UDWORD texPage;	// Which textpage is the tile in?
};

#define MAX_TILES 100
extern TILE_TEX_INFO tileTexInfo[MAX_TILES];

#endif
