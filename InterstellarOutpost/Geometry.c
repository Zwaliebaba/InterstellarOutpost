#include "pch.h"
#include "Geometry.h"
#include "Display3D.h"
#include "Droid.h"
#include "HCI.h"
#include "Map.h"
#include "ObjectDef.h"
#include "display.h"
#include "geo.h"
#include "ivisdef.h"
#include "ivispatch.h"
#include "objmem.h"

void testAngles(void);

/* The arc over which bullets fly */
UBYTE sineHeightTable[SIZE_SINE_TABLE];

void initBulletTable(void)
{
  for (UDWORD i = 0; i < SIZE_SINE_TABLE; i++)
  {
    UBYTE height = (UBYTE)(AMPLITUDE_HEIGHT * sin(i * deg));
    sineHeightTable[i] = height;
  }
}

/* Angle returned is reflected in line x=0 */
SDWORD calcDirection(const UDWORD x0, const UDWORD y0, const UDWORD x1, const UDWORD y1)
{
  SDWORD xDif = x1 - x0;

  /* Watch out here - should really be y1-y0, but coordinate system is reversed in Y */
  SDWORD yDif = y0 - y1;
  double angle = atan2(yDif, xDif);
  angle = 180 * (angle / pi);
  SDWORD angleInt = (SDWORD)angle;

  angleInt += 90;
  if (angleInt < 0)
    angleInt += 360;

  ASSERT_TEXT(angleInt >= 0 && angleInt < 360, "calcDirection: droid direction out of range");

  return angleInt;
}

// -------------------------------------------------------------------------------------------
/*	A useful function and one that should have been written long ago, assuming of course
	that is hasn't been!!!! Alex M, 24th Sept, 1998. Returns the nearest unit
	to a given world coordinate - we can choose whether we require that the unit be
	selected or not... Makes sending the most logical unit to do something very easy. 

  NB*****THIS WON'T PICK A VTOL DROID*****
*/

DROID* getNearestDroid(const UDWORD x, const UDWORD y, const BOOL bSelected)
{
  DROID *psDroid, *psBestUnit;
  UDWORD bestSoFar;

  /* Go thru' all the droids  - how often have we seen this - a MACRO maybe? */
  for (psDroid = apsDroidLists[selectedPlayer], psBestUnit = NULL, bestSoFar = UDWORD_MAX; psDroid; psDroid = psDroid->psNext)
  {
    if (!vtolDroid(psDroid))
    {
      /* Clever (?) bit that reads whether we're interested in droids being selected or not */
      if (bSelected ? psDroid->selected : TRUE)
      {
        /* Get the differences */
        UDWORD xDif = abs(psDroid->x - x);
        UDWORD yDif = abs(psDroid->y - y);
        /* Approximates the distance away - using a sqrt approximation */
        UDWORD dist = max(xDif, yDif) + (min(xDif, yDif)) / 2;	// approximates, but never more than 11% out...
        /* Is this the nearest one we got so far? */
        if (dist < bestSoFar)
        {
          /* Yes, then keep a record of the distance for comparison... */
          bestSoFar = dist;
          /* ..and store away the droid responsible */
          psBestUnit = psDroid;
        }
      }
    }
  }
  return psBestUnit;
}

// -------------------------------------------------------------------------------------------

/* Returns non-zero if a point is in a 4 sided polygon */
/* See header file for definition of QUAD */
int inQuad(const POINT* pt, const QUAD* quad)
{
  int i, j, c = 0;

  for (i = 0, j = 3; i < 4; j = i++)
  {
    if (((quad->coords[i].y <= pt->y AND pt->y < quad->coords[j].y) OR (quad->coords[j].y <= pt->y AND pt->y < quad->coords[i].y))
      AND pt->x < (quad->coords[j].x - quad->coords[i].x) * (pt->y - quad->coords[i].y) / (quad->coords[j].y - quad->coords[i].y) +
      quad->coords[i].x)

      c = !c;
  }

  return c;
}

UDWORD adjustDirection(const SDWORD present, const SDWORD difference)
{
  SDWORD sum = present + difference;

  if (sum < 0)
    return (UDWORD)(360 + sum);
  if (sum > 360)
    return (UDWORD)(sum - 360);
  return (UDWORD)sum;
}

/* Return a signed difference in direction : a - b
 * result is 180 .. -180
 */
SDWORD directionDiff(const SDWORD a, const SDWORD b)
{
  SDWORD diff = a - b;

  if (diff > 180)
    return diff - 360;
  if (diff < -180)
    return 360 + diff;

  return diff;
}

void WorldPointToScreen(const iPoint* worldPt, iPoint* screenPt)
{
  iVector vec, null;
  //MAPTILE	*psTile;
  /* Get into game context */
  /* Get the x,z translation components */
  int32 rx = g_player.p.x & TILE_UNITS - 1;
  int32 rz = g_player.p.z & TILE_UNITS - 1;

  /* Push identity matrix onto stack */
  iV_MatrixBegin();

  /* Set the camera position */
  pie_MATTRANS(camera.p.x, camera.p.y, camera.p.z);

  /* Rotate for the player */
  iV_MatrixRotateZ(g_player.r.z);
  iV_MatrixRotateX(g_player.r.x);
  iV_MatrixRotateY(g_player.r.y);

  /* Translate */
  iV_TRANSLATE(-rx, -g_player.p.y, rz);

  /* No rotation is necessary*/
  null.x = 0;
  null.y = 0;
  null.z = 0;

  /* Pull out coords now, because we use them twice */
  UDWORD worldX = worldPt->x;
  UDWORD worldY = worldPt->y;

  /* Get the coordinates of the object into the grid */
  vec.x = worldX - g_player.p.x - terrainMidX * TILE_UNITS;
  vec.z = terrainMidY * TILE_UNITS - (worldY - g_player.p.z);

  /* Which tile is it on? - In order to establish height (y coordinate in 3 space) */
  //	psTile = mapTile(worldX/TILE_UNITS,worldY/TILE_UNITS);
  //	vec.y = psTile->height;
  vec.y = map_Height(worldX / TILE_UNITS, worldY / TILE_UNITS);

  /* Set matrix context to local - get an identity matrix */
  iV_MatrixBegin();

  /* Translate */
  iV_TRANSLATE(vec.x, vec.y, vec.z);
  SDWORD xShift = g_player.p.x & TILE_UNITS - 1;
  SDWORD zShift = g_player.p.z & TILE_UNITS - 1;

  /* Translate */
  iV_TRANSLATE(xShift, 0, -zShift);

  /* Project - no rotation being done. So effectively mapping from 3 space to 2 space */
  pie_RotProj(&null, screenPt);

  /* Pop remaining matrices */
  pie_MatEnd();
  pie_MatEnd();
}

/*	Calculates the RELATIVE screen coords of a game object from its BASE_OBJECT pointer */
/*	Alex - Saturday 5th July, 1997  */
/*	Returns result in POINT pt. They're relative in the sense that even if you pass
	a pointer to an object that isn't on screen, it'll still return a result - just that
	the coords may be negative or larger than screen dimensions in either (or both) axis (axes).
	Remember also, that the Y coordinate axis is reversed for our display in that increasing Y
	implies a movement DOWN the screen, and NOT up. */

void baseObjScreenCoords(const BASE_OBJECT* baseObj, iPoint* pt)
{
  iPoint worldPt;

  worldPt.x = baseObj->x;
  worldPt.y = baseObj->y;

  WorldPointToScreen(&worldPt, pt);
}

/* Get the structure pointer for a specified tile coord. NULL if no structure */
STRUCTURE* getTileStructure(const UDWORD x, const UDWORD y)
{
  /* No point in checking if there's no structure here! */
  if (!TILE_HAS_STRUCTURE(mapTile(x,y)))
    return NULL;

  /* Otherwise - see which one it is! */
  STRUCTURE* psReturn = NULL;
  /* Get the world coords for the tile centre */
  UDWORD centreX = (x << TILE_SHIFT) + TILE_UNITS / 2;
  UDWORD centreY = (y << TILE_SHIFT) + TILE_UNITS / 2;

  /* Go thru' all players - drop out if match though */
  for (UDWORD i = 0; i < MAX_PLAYERS AND !psReturn; i++)
  {
    /* Got thru' all structures for this player - again drop out if match */
    for (STRUCTURE* psStructure = apsStructLists[i]; psStructure AND !psReturn; psStructure = psStructure->psNext)
    {
      /* Get structure coords */
      UDWORD strX = psStructure->x;
      UDWORD strY = psStructure->y;
      /* And extents */
      UDWORD width = psStructure->pStructureType->baseWidth * TILE_UNITS;
      UDWORD breadth = psStructure->pStructureType->baseBreadth * TILE_UNITS;
      /* Within x boundary? */

      if (centreX > strX - width / 2 AND centreX < strX + width / 2)
      {
        if (centreY > strY - breadth / 2 AND centreY < strY + breadth / 2)
          psReturn = psStructure;
      }

      /*			if((centreX > (strX-width)) AND (centreX < (strX+width)) )
            {
              if((centreY > (strY-breadth)) AND (centreY < (strY+breadth)) )
              {
                psReturn = psStructure;
              }
            }
      */
    }
  }
  /* Send back either NULL or structure */
  return psReturn;
}

/* Sends back the feature on the specified tile - NULL if no feature */
FEATURE* getTileFeature(const UDWORD x, const UDWORD y)
{
  //UDWORD		i;

  /* No point in checking if there's no feature here! */
  if (!TILE_HAS_FEATURE(mapTile(x,y)))
    return NULL;

  /* Otherwise - see which one it is! */
  FEATURE* psReturn = NULL;
  /* Get the world coords for the tile centre */
  UDWORD centreX = (x << TILE_SHIFT) + TILE_UNITS / 2;
  UDWORD centreY = (y << TILE_SHIFT) + TILE_UNITS / 2;

  /* Go through all features for this player - again drop out if we get one */
  for (FEATURE* psFeature = apsFeatureLists[0]; psFeature AND !psReturn; psFeature = psFeature->psNext)
  {
    /* Get the features coords */
    UDWORD strX = psFeature->x;
    UDWORD strY = psFeature->y;
    /* And it's base dimensions */
    UDWORD width = psFeature->psStats->baseWidth * TILE_UNITS;
    UDWORD breadth = psFeature->psStats->baseBreadth * TILE_UNITS;
    /* Does tile centre lie within the area covered by base of feature? */
    /* First check for x */
    if (centreX > strX - width / 2 AND centreX < strX + width / 2)
    {
      /* Got a match on the x - now try y */
      if (centreY > strY - breadth / 2 AND centreY < strY + breadth / 2)
      {
        /* Got it! */
        psReturn = psFeature;
      }
    }
  }

  /* Send back either NULL or feature pointer */
  return psReturn;
}

/*	Will return a base_object pointer to either a structure or feature - depending 
	what's on tile. Returns NULL if nothing */
BASE_OBJECT* getTileOccupier(const UDWORD x, const UDWORD y)
{
  /* Firsty - check there is something on it?! */
  if (!TILE_OCCUPIED(mapTile(x,y)))
  {
    /* Nothing here at all! */
    return NULL;
  }

  /* Now check we can see it... */
  if (TEST_TILE_VISIBLE(selectedPlayer, mapTile(x,y)) == FALSE)
    return NULL;

  /* Has it got a fetaure? */
  if (TILE_HAS_FEATURE(mapTile(x,y)))
  {
    /* Return the feature */
    return (BASE_OBJECT*)getTileFeature(x, y);
  }
  /*	Otherwise check for a structure - we can do else here since a tile cannot
    have both a feature and structure simultaneously */
  if (TILE_HAS_STRUCTURE(mapTile(x,y)))
  {
    /* Send back structure pointer */
    return (BASE_OBJECT*)getTileStructure(x, y);
  }
  return nullptr;  // No feature or structure on tile
}

/* Will return the player who presently has a structure on the specified tile */
UDWORD getTileOwner(const UDWORD x, const UDWORD y)
{
  /* Arbitrary error code - player 8 (non existent) owns tile from invalid request */
  UDWORD retVal = MAX_PLAYERS;

  /* Check it has a structure - cannot have owner otherwise */
  if (!TILE_HAS_STRUCTURE(mapTile(x,y)))
    Fatal("Asking for the owner of a tile with no structure on it!!!");
  /* Get a pointer to the structure */
  STRUCTURE* psStruct = getTileStructure(x, y);

  /* Did we get one - failsafe really as TILE_HAS_STRUCTURE should get it */
  if (psStruct != NULL)
  {
    /* Pull out the player number */
    retVal = psStruct->player;
  }
  /* returns eith the player number or MAX_PLAYERS to signify error */
  return retVal;
}

void getObjectsOnTile(const MAPTILE* psTile)
{
  /*UDWORD	i;
  FEATURE	*psFeature;
  DROID	*psDroid;
  STRUCTURE	*psStructure;*/

  (void)psTile;
}

// Approximates a square root - never more than 11% out...
UDWORD dirtySqrt(const SDWORD x1, const SDWORD y1, const SDWORD x2, const SDWORD y2)
{
  UDWORD xDif = abs(x1 - x2);
  UDWORD yDif = abs(y1 - y2);

  UDWORD retVal = max(xDif, yDif) + min(xDif, yDif) / 2;
  return retVal;
}

//-----------------------------------------------------------------------------------
BOOL droidOnScreen(const DROID* psDroid, const SDWORD tolerance)
{
  if (DrawnInLastFrame(psDroid->sDisplay.frameNumber) == TRUE)
  {
    SDWORD dX = psDroid->sDisplay.screenX;
    SDWORD dY = psDroid->sDisplay.screenY;
    /* Is it on screen */
    if (dX > 0 - tolerance AND dY > 0 - tolerance AND dX < (SDWORD)(DISP_WIDTH + tolerance) AND dY < (SDWORD)(DISP_HEIGHT +
      tolerance))
      return TRUE;
  }
  return FALSE;
}

#ifdef PSX
void	processImpact(UDWORD worldX, UDWORD worldY, UBYTE severity, UDWORD tilesAcross)
{
	DebugTrace("processImpact not on PSX!\n");
}
#else
void processImpact(const UDWORD worldX, const UDWORD worldY, const UBYTE severity, UDWORD tilesAcross)
{
  //MAPTILE	*psTile;

  ASSERT_TEXT(severity<MAX_TILE_DAMAGE, "Damage is too severe");
  /* Make sure it's odd */
  if (!(tilesAcross & 0x01))
    tilesAcross -= 1;
  SDWORD tileX = (worldX >> TILE_SHIFT) - (tilesAcross / 2 - 1);
  SDWORD tileY = (worldY >> TILE_SHIFT) - (tilesAcross / 2 - 1);
  UDWORD maxDisplacement = (tilesAcross / 2 + 1) * TILE_UNITS;
  maxDisplacement = (UDWORD)((float)maxDisplacement * (float)1.42);
  UDWORD maxDistance = (UDWORD)sqrt((float)maxDisplacement * (float)maxDisplacement);

  if (tileX < 0)
    tileX = 0;
  if (tileY < 0)
    tileY = 0;

  for (UDWORD i = tileX; i < tileX + tilesAcross - 1; i++)
  {
    for (UDWORD j = tileY; j < tileY + tilesAcross - 1; j++)
    {
      /* Only process tiles that are on the map */
      if (tileX < (SDWORD)mapWidth AND tileY < (SDWORD)mapHeight)
      {
        UDWORD xDif = abs(worldX - (i << TILE_SHIFT));
        UDWORD yDif = abs(worldY - (j << TILE_SHIFT));
        UDWORD distance = (UDWORD)sqrt((float)(xDif * xDif) + (float)(yDif * yDif));
        float multiplier = 1 - (float)distance / (float)maxDistance;
        multiplier = (float)(1.0 - (float)distance / (float)maxDistance);
        /* Are we talking less than 15% damage? i.e - at the edge of carater? */
        if (multiplier < 0.15)
        {
          /* In which case make the crater edge have jagged edges */
          multiplier += (float)((float)(20 - rand() % 40) * 0.01);
        }

        UDWORD height = mapTile(i, j)->height;
        UDWORD damage = (UDWORD)((float)severity * multiplier);
        SDWORD newHeight = height - damage;
        if (newHeight < 0)
          newHeight = 0;
        setTileHeight(i, j, newHeight);
      }
    }
  }
}
#endif
