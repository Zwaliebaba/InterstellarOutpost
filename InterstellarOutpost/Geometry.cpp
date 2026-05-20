#include "pch.h"
#include "Geometry.h"
#include "Display3D.h"
#include "HCI.h"
#include "Map.h"
#include "ObjectDef.h"
#include "display.h"
#include "ivispatch.h"
#include "Transform.h"

void testAngles(void);

/* The arc over which bullets fly */
uint8_t sineHeightTable[SIZE_SINE_TABLE];

void initBulletTable(void)
{
  for (uint32_t i = 0; i < SIZE_SINE_TABLE; i++)
  {
    uint8_t height = static_cast<uint8_t>((AMPLITUDE_HEIGHT * sin(i * deg)));
    sineHeightTable[i] = height;
  }
}

/* Angle returned is reflected in line x=0 */
int32_t calcDirection(uint32_t x0, uint32_t y0, uint32_t x1, uint32_t y1)
{
  int32_t xDif = (x1 - x0);

  /* Watch out here - should really be y1-y0, but coordinate system is reversed in Y */
  int32_t yDif = (y0 - y1);
  double angle = atan2(yDif, xDif);
  angle = 180 * (angle / pi);
  int32_t angleInt = static_cast<int32_t>(angle);

  angleInt += 90;
  if (angleInt < 0)
    angleInt += 360;

  ASSERT_TEXT(angleInt >= 0 && angleInt < 360, "calcDirection: droid direction out of range");

  return (angleInt);
}

/*	A useful function and one that should have been written long ago, assuming of course
	that is hasn't been!!!! Alex M, 24th Sept, 1998. Returns the nearest unit
	to a given world coordinate - we can choose whether we require that the unit be
	selected or not... Makes sending the most logical unit to do something very easy. 

  NB*****THIS WON'T PICK A VTOL DROID*****
*/

DROID* getNearestDroid(uint32_t x, uint32_t y, bool bSelected)
{
  DROID* psBestUnit;
  uint32_t bestSoFar;

  /* Go thru' all the droids  - how often have we seen this - a MACRO maybe? */
  psBestUnit = nullptr;
  bestSoFar = UINT32_MAX;
  for (DROID* psDroid : apsDroidLists[selectedPlayer])
    if (!vtolDroid(psDroid))
      /* Clever (?) bit that reads whether we're interested in droids being selected or not */
      if ((bSelected ? psDroid->selected : true))
      {
        /* Get the differences */
        uint32_t xDif = fabs(psDroid->x - x);
        uint32_t yDif = fabs(psDroid->y - y);
        /* Approximates the distance away - using a sqrt approximation */
        uint32_t dist = std::max(xDif, yDif) + (std::min(xDif, yDif)) / 2;	// approximates, but never more than 11% out...
        /* Is this the nearest one we got so far? */
        if (dist < bestSoFar)
        {
          /* Yes, then keep a record of the distance for comparison... */
          bestSoFar = dist;
          /* ..and store away the droid responsible */
          psBestUnit = psDroid;
        }
      }
  return (psBestUnit);
}

/* Returns non-zero if a point is in a 4 sided polygon */
/* See header file for definition of QUAD */
int inQuad(POINT* pt, QUAD* quad)
{
  int i, j, c = 0;

  for (i = 0, j = 3; i < 4; j = i++)
    if ((((quad->coords[i].y <= pt->y) && (pt->y < quad->coords[j].y)) || ((quad->coords[j].y <= pt->y) && (pt->y < quad->coords[i].y))) && (pt->x
      < (quad->coords[j].x - quad->coords[i].x) * (pt->y - quad->coords[i].y) / (quad->coords[j].y - quad->coords[i].y) + quad->coords[i].x))

      c = !c;

  return c;
}

uint32_t adjustDirection(int32_t present, int32_t difference)
{
  int32_t sum = present + difference;
  if (sum >= 0 && sum <= 360)
    return static_cast<uint32_t>(sum);

  if (sum < 0)
    return static_cast<uint32_t>(360 + sum);

  if (sum > 360)
    return static_cast<uint32_t>(sum - 360);
  return 0;
}

/* Return a signed difference in direction : a - b
 * result is 180 .. -180
 */
int32_t directionDiff(int32_t a, int32_t b)
{
  int32_t diff = a - b;

  if (diff > 180)
    return diff - 360;
  if (diff < -180)
    return 360 + diff;

  return diff;
}

void WorldPointToScreen(iPoint* worldPt, iPoint* screenPt)
{
  iVector vec, null;
  //MAPTILE	*psTile;
  /* Get into game context */
  /* Get the x,z translation components */
  int32 rx = g_player.p.x & (TILE_UNITS - 1);
  int32 rz = g_player.p.z & (TILE_UNITS - 1);

  /* Push identity matrix onto stack */
  Transform::Push();

  /* Set the camera position */
  Transform::SetTranslation(camera.p.x, camera.p.y, camera.p.z);

  /* Rotate for the player */
  Transform::RotateZ(g_player.r.z);
  Transform::RotateX(g_player.r.x);
  Transform::RotateY(g_player.r.y);

  /* Translate */
  Transform::Translate(-rx, -g_player.p.y, rz);

  /* No rotation is necessary*/
  null.x = 0;
  null.y = 0;
  null.z = 0;

  /* Pull out coords now, because we use them twice */
  uint32_t worldX = worldPt->x;
  uint32_t worldY = worldPt->y;

  /* Get the coordinates of the object into the grid */
  vec.x = (worldX - g_player.p.x) - terrainMidX * TILE_UNITS;
  vec.z = terrainMidY * TILE_UNITS - (worldY - g_player.p.z);

  /* Which tile is it on? - In order to establish height (y coordinate in 3 space) */
  //	psTile = mapTile(worldX/TILE_UNITS,worldY/TILE_UNITS);
  //	vec.y = psTile->height;
  vec.y = map_Height(worldX / TILE_UNITS, worldY / TILE_UNITS);

  /* Set matrix context to local - get an identity matrix */
  Transform::Push();

  /* Translate */
  Transform::Translate(vec.x, vec.y, vec.z);
  int32_t xShift = g_player.p.x & (TILE_UNITS - 1);
  int32_t zShift = g_player.p.z & (TILE_UNITS - 1);

  /* Translate */
  Transform::Translate(xShift, 0, -zShift);

  /* Project - no rotation being done. So effectively mapping from 3 space to 2 space */
  Transform::Project(&null, screenPt);

  /* Pop remaining matrices */
  Transform::Pop();
  Transform::Pop();
}

/*	Calculates the RELATIVE screen coords of a game object from its BASE_OBJECT pointer */
/*	Alex - Saturday 5th July, 1997  */
/*	Returns result in POINT pt. They're relative in the sense that even if you pass
	a pointer to an object that isn't on screen, it'll still return a result - just that
	the coords may be negative or larger than screen dimensions in either (or both) axis (axes).
	Remember also, that the Y coordinate axis is reversed for our display in that increasing Y
	implies a movement DOWN the screen, and NOT up. */

void baseObjScreenCoords(BASE_OBJECT* baseObj, iPoint* pt)
{
  iPoint worldPt;

  worldPt.x = baseObj->x;
  worldPt.y = baseObj->y;

  WorldPointToScreen(&worldPt, pt);
}

/* Get the structure pointer for a specified tile coord. NULL if no structure */
STRUCTURE* getTileStructure(uint32_t x, uint32_t y)
{
  /* No point in checking if there's no structure here! */
  if (!TILE_HAS_STRUCTURE(mapTile(x,y)))
    return (nullptr);

  /* Otherwise - see which one it is! */
  STRUCTURE* psReturn = nullptr;
  /* Get the world coords for the tile centre */
  uint32_t centreX = (x << TILE_SHIFT) + (TILE_UNITS / 2);
  uint32_t centreY = (y << TILE_SHIFT) + (TILE_UNITS / 2);

  /* Go thru' all players - drop out if match though */
  for (uint32_t i = 0; i < MAX_PLAYERS && !psReturn; i++)
    /* Got thru' all structures for this player - again drop out if match */
    for (STRUCTURE* psStructure : apsStructLists[i])
    {
      if (psReturn)
        break;
      /* Get structure coords */
      uint32_t strX = psStructure->x;
      uint32_t strY = psStructure->y;
      /* And extents */
      uint32_t width = psStructure->pStructureType->baseWidth * TILE_UNITS;
      uint32_t breadth = psStructure->pStructureType->baseBreadth * TILE_UNITS;
      /* Within x boundary? */

      if ((centreX > (strX - (width / 2))) && (centreX < (strX + (width / 2))))
        if ((centreY > (strY - (breadth / 2))) && (centreY < (strY + (breadth / 2))))
          psReturn = psStructure;
    }
  /* Send back either NULL or structure */
  return (psReturn);
}

/* Sends back the feature on the specified tile - NULL if no feature */
FEATURE* getTileFeature(uint32_t x, uint32_t y)
{
  /* No point in checking if there's no feature here! */
  if (!TILE_HAS_FEATURE(mapTile(x,y)))
    return (nullptr);

  /* Otherwise - see which one it is! */
  FEATURE* psReturn = nullptr;
  /* Get the world coords for the tile centre */
  uint32_t centreX = (x << TILE_SHIFT) + (TILE_UNITS / 2);
  uint32_t centreY = (y << TILE_SHIFT) + (TILE_UNITS / 2);

  /* Go through all features for this player - again drop out if we get one */
  for (FEATURE* psFeature : apsFeatureLists[0])
  {
    if (psReturn)
      break;
    /* Get the features coords */
    uint32_t strX = psFeature->x;
    uint32_t strY = psFeature->y;
    /* And it's base dimensions */
    uint32_t width = psFeature->psStats->baseWidth * TILE_UNITS;
    uint32_t breadth = psFeature->psStats->baseBreadth * TILE_UNITS;
    /* Does tile centre lie within the area covered by base of feature? */
    /* First check for x */
    if ((centreX > (strX - (width / 2))) && (centreX < (strX + (width / 2))))
      /* Got a match on the x - now try y */
      if ((centreY > (strY - (breadth / 2))) && (centreY < (strY + (breadth / 2))))
        /* Got it! */
        psReturn = psFeature;
  }

  /* Send back either NULL or feature pointer */
  return (psReturn);
}

/*	Will return a base_object pointer to either a structure or feature - depending 
	what's on tile. Returns NULL if nothing */
BASE_OBJECT* getTileOccupier(uint32_t x, uint32_t y)
{
  //DBPRINTF(("gto x=%d y=%d (%d,%d)\n",x,y,x*TILE_UNITS,y*TILE_UNITS);
  /* Firsty - check there is something on it?! */
  if (!TILE_OCCUPIED(mapTile(x,y)))
    //DBPRINTF(("gto nothing\n");
    /* Nothing here at all! */
    return (nullptr);

  /* Now check we can see it... */
  if (TEST_TILE_VISIBLE(selectedPlayer, mapTile(x,y)) == false)
    return (nullptr);

  /* Has it got a fetaure? */
  if (TILE_HAS_FEATURE(mapTile(x,y)))
    //DBPRINTF(("gto feature\n");
    /* Return the feature */
    return ((BASE_OBJECT*)getTileFeature(x, y));
  /*	Otherwise check for a structure - we can do else here since a tile cannot
  have both a feature and structure simultaneously */
  if (TILE_HAS_STRUCTURE(mapTile(x,y)))
    //DBPRINTF(("gto structure\n");
    /* Send back structure pointer */
    return ((BASE_OBJECT*)getTileStructure(x, y));
  return nullptr;
}

/* Will return the player who presently has a structure on the specified tile */
uint32_t getTileOwner(uint32_t x, uint32_t y)
{
  /* Arbitrary error code - player 8 (non existent) owns tile from invalid request */
  uint32_t retVal = MAX_PLAYERS;

  /* Check it has a structure - cannot have owner otherwise */
  if (!TILE_HAS_STRUCTURE(mapTile(x,y)))
    Fatal("Asking for the owner of a tile with no structure on it!!!");
  else
  {
    /* Get a pointer to the structure */
    STRUCTURE* psStruct = getTileStructure(x, y);

    /* Did we get one - failsafe really as TILE_HAS_STRUCTURE should get it */
    if (psStruct != nullptr)
      /* Pull out the player number */
      retVal = psStruct->player;
  }
  /* returns eith the player number or MAX_PLAYERS to signify error */
  return (retVal);
}

void getObjectsOnTile(MAPTILE* psTile)
{
  /*UDWORD	i;
  FEATURE	*psFeature;
  DROID	*psDroid;
  STRUCTURE	*psStructure;*/

  (void)psTile;
}

// Approximates a square root - never more than 11% out...
uint32_t dirtySqrt(int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
  uint32_t xDif = fabs(x1 - x2);
  uint32_t yDif = fabs(y1 - y2);

  uint32_t retVal = (std::max(xDif, yDif) + (std::min(xDif, yDif) / 2));
  return (retVal);
}

bool droidOnScreen(DROID* psDroid, int32_t tolerance)
{
  if (DrawnInLastFrame(psDroid->sDisplay.frameNumber) == true)
  {
    int32_t dX = psDroid->sDisplay.screenX;
    int32_t dY = psDroid->sDisplay.screenY;
    /* Is it on screen */
    if (dX > (0 - tolerance) && dY > (0 - tolerance) && dX < static_cast<int32_t>(DISP_WIDTH() + tolerance) && dY < static_cast<int32_t>((DISP_HEIGHT
      + tolerance)))
      return (true);
  }
  return (false);
}

void processImpact(uint32_t worldX, uint32_t worldY, uint8_t severity, uint32_t tilesAcross)
{
  //MAPTILE	*psTile;

  ASSERT_TEXT(severity<MAX_TILE_DAMAGE,"Damage is too severe");
  /* Make sure it's odd */
  if (!(tilesAcross & 0x01))
    tilesAcross -= 1;
  int32_t tileX = ((worldX >> TILE_SHIFT) - (tilesAcross / 2 - 1));
  int32_t tileY = ((worldY >> TILE_SHIFT) - (tilesAcross / 2 - 1));
  uint32_t maxDisplacement = ((tilesAcross / 2 + 1) * TILE_UNITS);
  maxDisplacement = static_cast<uint32_t>((float)maxDisplacement * (float)1.42);
  uint32_t maxDistance = static_cast<uint32_t>(sqrt(((float)maxDisplacement * (float)maxDisplacement)));

  if (tileX < 0)
    tileX = 0;
  if (tileY < 0)
    tileY = 0;

  for (uint32_t i = tileX; i < tileX + tilesAcross - 1; i++)
    for (uint32_t j = tileY; j < tileY + tilesAcross - 1; j++)
      /* Only process tiles that are on the map */
      if (tileX < static_cast<int32_t>(mapWidth) && tileY < static_cast<int32_t>(mapHeight))
      {
        uint32_t xDif = fabs(worldX - (i << TILE_SHIFT));
        uint32_t yDif = fabs(worldY - (j << TILE_SHIFT));
        uint32_t distance = static_cast<uint32_t>(sqrt(((float)(xDif * xDif) + (float)(yDif * yDif))));
        float multiplier = (1 - static_cast<float>(distance) / static_cast<float>(maxDistance));
        multiplier = static_cast<float>(1.0 - ((float)distance / (float)maxDistance));
        /* Are we talking less than 15% damage? i.e - at the edge of carater? */
        if (multiplier < 0.15)
          /* In which case make the crater edge have jagged edges */
          multiplier += static_cast<float>((float)(20 - rand() % 40) * 0.01);

        uint32_t height = mapTile(i, j)->height;
        uint32_t damage = static_cast<uint32_t>((float)severity * multiplier);
        int32_t newHeight = height - damage;
        if (newHeight < 0)
          newHeight = 0;
        setTileHeight(i, j, newHeight);
      }
}
