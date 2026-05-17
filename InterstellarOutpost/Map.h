/*
 * Map.h
 *
 * Definitions for the map structure
 *
 */
#ifndef _map_h
#define _map_h

#include "Objects.h"

#define	TIB_VIS0		=	0x1,	// Visibility bits - can also be accessed as a byte (as a whole).
#define TIB_VIS1		=	0x2,
#define TIB_VIS2		=	0x4,
#define	TIB_VIS3		=	0x8,
#define	TIB_VIS4		=	0x10,
#define	TIB_VIS5		=	0x20,
#define	TIB_VIS6		=	0x40,
#define	TIB_VIS7		=	0x80,

/* The different types of terrain as far as the game is concerned */
using TYPE_OF_TERRAIN = enum _terrain_type
{
  TER_SAND,
  TER_SANDYBRUSH,
  TER_BAKEDEARTH,
  TER_GREENMUD,
  TER_REDBRUSH,
  TER_PINKROCK,
  TER_ROAD,
  TER_WATER,
  TER_CLIFFFACE,
  TER_RUBBLE,
  TER_SHEETICE,
  TER_SLUSH,

  TER_MAX,
};

/* change these if you change above - maybe wrap up in enumerate? */
#define	TERRAIN_TYPES	TER_MAX

using TYPE_SPEEDS = enum _tts
{
  TILE_TYPE,
  SPEED,
  MARKER,
};
extern uint32_t relativeSpeeds[TERRAIN_TYPES][MARKER];

#define TALLOBJECT_YMAX		(200)
#define TALLOBJECT_ADJUST	(200)

/* Flags for whether texture tiles are flipped in X and Y or rotated */
#define TILE_XFLIP		0x8000
#define TILE_YFLIP		0x4000
#define TILE_ROTMASK	0x3000
#define TILE_ROTSHIFT	12
#define TILE_TRIFLIP	0x0800	// This bit describes the direction the tile is split into 2 triangles (same as triangleFlip)
#define TILE_HILIGHT	0x0400	// set when the tile has the structure cursor over it

// NASTY - this should be in tileInfoBits but there isn't any room left
#define TILE_NOTBLOCKING	0x0200	// units can drive on this even if there is a structure or feature on it

#define TILE_NUMMASK	0x01ff
#define TILE_BITMASK	0xfe00

#define BITS_STRUCTURE	0x1
#define BITS_FEATURE	0x2
#define BITS_NODRAWTILE	0x4
//#define	BITS_TILE_HIGHLIGHT 0x8
#define BITS_SMALLSTRUCTURE	0x8			// show small structures - tank traps / bunkers
#define BITS_FPATHBLOCK	0x10		// bit set temporarily by find path to mark a blocking tile
#define BITS_WALL		0x20
#define BITS_GATEWAY	0x40		// bit set to show a gateway on the tile
#define BITS_TALLSTRUCTURE 0x80		// bit set to show a tall structure which camera needs to avoid.

/*#ifdef _WIN32	// Extra tile info bits.... _WIN32 only
#define	EXTRA_BITS_SENSOR	0x1
#define	EXTRA_BITS_2		0x2
#define	EXTRA_BITS_3		0x4
#define	EXTRA_BITS_4		0x8
#define	EXTRA_BITS_5		0x10
#define	EXTRA_BITS_6		0x20
#define	EXTRA_BITS_7		0x40
#define	EXTRA_BITS_8		0x80
#endif*/

#define BITS_STRUCTURE_MASK	0xfe
#define BITS_FEATURE_MASK	0xfd
#define BITS_OCCUPIED_MASK	0xfc

#define TILE_IS_NOTBLOCKING(x)	(x->texture & TILE_NOTBLOCKING)

#define TILE_IMPOSSIBLE(x)		((TILE_HAS_STRUCTURE(x)) && (TILE_HAS_FEATURE(x)))
#define BITS_OCCUPIED			(BITS_STRUCTURE | BITS_FEATURE | BITS_WALL)
#define TILE_OCCUPIED(x)		(x->tileInfoBits & BITS_OCCUPIED)
#define TILE_HAS_STRUCTURE(x)	(x->tileInfoBits & BITS_STRUCTURE)
#define TILE_HAS_FEATURE(x)		(x->tileInfoBits & BITS_FEATURE)
#define TILE_DRAW(x)			(!((x)->tileInfoBits & BITS_NODRAWTILE))
//#define TILE_HIGHLIGHT(x)		(x->tileInfoBits & BITS_TILE_HIGHLIGHT)
#define TILE_HIGHLIGHT(x)		(x->texture & TILE_HILIGHT)
#define TILE_HAS_TALLSTRUCTURE(x)	(x->tileInfoBits & BITS_TALLSTRUCTURE)
#define TILE_HAS_SMALLSTRUCTURE(x)	(x->tileInfoBits & BITS_SMALLSTRUCTURE)

/*
#ifdef _WIN32		// I've even set them up for you...:-)
#define TILE_IN_SENSORRANGE(x)	(x->tileExtraBits & EXTRA_BITS_SENSOR)
#define TILE_EXTRA_BIT2_SET(x)	(x->tileExtraBits & EXTRA_BITS_2)
#define TILE_EXTRA_BIT3_SET(x)	(x->tileExtraBits & EXTRA_BITS_3)
#define TILE_EXTRA_BIT4_SET(x)	(x->tileExtraBits & EXTRA_BITS_4)
#define TILE_EXTRA_BIT5_SET(x)	(x->tileExtraBits & EXTRA_BITS_5)
#define TILE_EXTRA_BIT6_SET(x)	(x->tileExtraBits & EXTRA_BITS_6)
#define TILE_EXTRA_BIT7_SET(x)	(x->tileExtraBits & EXTRA_BITS_7)
#define TILE_EXTRA_BIT8_SET(x)	(x->tileExtraBits & EXTRA_BITS_8)
#endif
*/
#define SET_TILE_NOTBLOCKING(x)	(x->texture |= TILE_NOTBLOCKING)
#define CLEAR_TILE_NOTBLOCKING(x)	(x->texture &= ~TILE_NOTBLOCKING)

#define SET_TILE_STRUCTURE(x)	(x->tileInfoBits = (uint8_t)(((x->tileInfoBits & (~BITS_OCCUPIED))) | BITS_STRUCTURE))
#define SET_TILE_FEATURE(x)		(x->tileInfoBits = (uint8_t)(((x->tileInfoBits & (~BITS_OCCUPIED))) | BITS_FEATURE))
#define SET_TILE_EMPTY(x)		(x->tileInfoBits = (uint8_t) (x->tileInfoBits & (~BITS_OCCUPIED)) )
#define SET_TILE_NODRAW(x)		(x->tileInfoBits = (uint8_t)((x)->tileInfoBits | BITS_NODRAWTILE))
#define CLEAR_TILE_NODRAW(x)	(x->tileInfoBits = (uint8_t)((x)->tileInfoBits & (~BITS_NODRAWTILE)))
#define SET_TILE_HIGHLIGHT(x)	(x->texture = (uint16_t)((x)->texture | TILE_HILIGHT))
#define CLEAR_TILE_HIGHLIGHT(x)	(x->texture = (uint16_t)((x)->texture & (~TILE_HILIGHT)))
#define SET_TILE_TALLSTRUCTURE(x)	(x->tileInfoBits = (uint8_t)((x)->tileInfoBits | BITS_TALLSTRUCTURE))
#define CLEAR_TILE_TALLSTRUCTURE(x)	(x->tileInfoBits = (uint8_t)((x)->tileInfoBits & (~BITS_TALLSTRUCTURE)))
#define SET_TILE_SMALLSTRUCTURE(x)	(x->tileInfoBits = (uint8_t)((x)->tileInfoBits | BITS_SMALLSTRUCTURE))
#define CLEAR_TILE_SMALLSTRUCTURE(x)	(x->tileInfoBits = (uint8_t)((x)->tileInfoBits & (~BITS_SMALLSTRUCTURE)))

// Multiplier for the tile height
#define	ELEVATION_SCALE	2

/* Allows us to do if(TRI_FLIPPED(psTile)) */
#define TRI_FLIPPED(x)		(x->texture & TILE_TRIFLIP)
/* Flips the triangle partition on a tile pointer */
#define TOGGLE_TRIFLIP(x)	(x->texture = (uint16_t)(x->texture ^ TILE_TRIFLIP))

/* Can player number p see tile t? */
#define TEST_TILE_VISIBLE(p,t)	( (t->tileVisBits) & (1<<p) )

/* Set a tile to be visible for a player */
#define SET_TILE_VISIBLE(p,t) t->tileVisBits = (uint8_t)(t->tileVisBits | (1<<p))

#define MAX_TILE_TEXTURES	255

extern uint8_t terrainTypes[MAX_TILE_TEXTURES];

#define TERRAIN_TYPE(x) terrainTypes[x->texture & TILE_NUMMASK]

/* Information stored with each tile */
// The name is now changed to MAPTILE to allow correct compilation on the PlayStation

struct MAPTILE
{
  uint8_t tileInfoBits;
  uint8_t tileVisBits;	// COMPRESSED - bit per player
  uint8_t height;			// The height at the top left of the tile
  uint8_t illumination;	// How bright is this tile?
  uint16_t texture;		// Which graphics texture is on this tile
  uint8_t bMaxed;
  uint8_t level;

  uint8_t inRange;		// sensor range display.
};

/* The maximum map size */
#define MAP_MAXWIDTH	256
#define MAP_MAXHEIGHT	256
#define MAP_MAXAREA		(256*256)
#define TILE_MAX_HEIGHT		(255 * ELEVATION_SCALE)
#define TILE_MIN_HEIGHT		  0

/* The size and contents of the map */
extern uint32_t mapWidth, mapHeight;
extern MAPTILE* psMapTiles;

/* The shift on the y coord when calculating into the map */
extern uint32_t mapShift;

#ifdef NECROMANCER
/* The number of units accross a tile */
#define TILE_UNITS	64

/* The shift on a coordinate to get the tile coordinate */
#define TILE_SHIFT	6

/* The mask to get internal tile coords from a full coordinate */
#define TILE_MASK	0x3f
#else
/* The number of units accross a tile */
#define TILE_UNITS	128

/* The shift on a coordinate to get the tile coordinate */
#define TILE_SHIFT	7

/* The mask to get internal tile coords from a full coordinate */
#define TILE_MASK	0x7f
#endif

/* Shutdown the map module */
bool mapShutdown(void);

/* Create a new map of a specified size */
bool mapNew(uint32_t width, uint32_t height);

/* Load the map data */
bool mapLoad(uint8_t* pFileData, uint32_t fileSize);

/* Save the map data */
bool mapSave(uint8_t** ppFileData, uint32_t* pFileSize);

/* Load map texture info */
void mapLoadTexture(void);

/* Save the current map texture info */
void mapSaveTexture(void);

/* A post process for the water tiles in map to ensure height integrity */
void mapWaterProcess(void);

#define FUNCINLINE _inline

/* Return a pointer to the tile structure at x,y */
FUNCINLINE MAPTILE* mapTile(uint32_t x, uint32_t y)
{
  ASSERT_TEXT(x < mapWidth, "mapTile: x coordinate bigger than map width");
  ASSERT_TEXT(y < mapHeight, "mapTile: y coordinate bigger than map height");

  return psMapTiles + x + (y * mapWidth);
}

/* Return height of tile at x,y */
//FUNCINLINE SDWORD map_TileHeight(UDWORD x, UDWORD y)
FUNCINLINE int16_t map_TileHeight(uint32_t x, uint32_t y)
{
  x = x >= (mapWidth) ? (mapWidth - 1) : x;
  y = y >= (mapHeight) ? (mapHeight - 1) : y;

  ASSERT_TEXT(x < mapWidth, "mapTile: x coordinate bigger than map width");
  ASSERT_TEXT(y < mapHeight, "mapTile: y coordinate bigger than map height");

  return static_cast<int16_t>((psMapTiles[x + (y * mapWidth)].height) * ELEVATION_SCALE);
}

/*sets the tile height */
FUNCINLINE void setTileHeight(uint32_t x, uint32_t y, uint32_t height)
{
  ASSERT_TEXT(x < mapWidth, "mapTile: x coordinate bigger than map width");
  ASSERT_TEXT(y < mapHeight, "mapTile: y coordinate bigger than map height");
  psMapTiles[x + (y * mapWidth)].height = static_cast<uint8_t>(height / ELEVATION_SCALE);
}

/* Return whether a tile coordinate is on the map */
FUNCINLINE bool tileOnMap(int32_t x, int32_t y)
{
  return (x >= 0) && (x < static_cast<int32_t>(mapWidth)) && (y >= 0) && (y < static_cast<int32_t>(mapHeight));
}

/* Return whether a world coordinate is on the map */
FUNCINLINE bool worldOnMap(int32_t x, int32_t y)
{
  return (x >= 0) && (x < (static_cast<int32_t>(mapWidth) << TILE_SHIFT)) && (y >= 0) && (y < (static_cast<int32_t>(mapHeight) << TILE_SHIFT));
}

/* Store a map coordinate and it's associated tile, used by mapCalcLine */
struct TILE_COORD
{
  uint32_t x, y;
  MAPTILE* psTile;
};

/* The map tiles generated by map calc line */
extern TILE_COORD* aMapLinePoints;

/* work along a line on the map storing the points in aMapLinePoints.
 * pNumPoints is set to the number of points generated.
 * The start and end points are in TILE coordinates.
 */
void mapCalcLine(uint32_t startX, uint32_t startY, uint32_t endX, uint32_t endY, uint32_t* pNumPoints);

/* Same as mapCalcLine, but does a wider line in the map */
void mapCalcAALine(int32_t X1, int32_t Y1, int32_t X2, int32_t Y2, uint32_t* pNumPoints);

/* Return height of x,y */
//extern SDWORD map_Height(UDWORD x, UDWORD y);
int16_t map_Height(uint32_t x, uint32_t y);

/* returns TRUE if object is above ground */
bool mapObjIsAboveGround(BASE_OBJECT* psObj);

/* returns the max and min height of a tile by looking at the four corners 
   in tile coords */
void getTileMaxMin(uint32_t x, uint32_t y, uint32_t* pMax, uint32_t* pMin);

MAPTILE* GetCurrentMap(void);	// returns a pointer to the current loaded map data
uint32_t GetHeightOfMap(void);
uint32_t GetWidthOfMap(void);
bool readVisibilityData(uint8_t* pFileData, uint32_t fileSize);
bool writeVisibilityData(char* pFileName);
void mapFreeTilesAndStrips(void);

//scroll min and max values
extern int32_t scrollMinX, scrollMaxX, scrollMinY, scrollMaxY;
extern bool bDoneWater;

#endif
