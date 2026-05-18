#include "pch.h"
#include "Visibility.h"
#include "AdvVis.h"
#include "Cluster.h"
#include "GTime.h"
#include "Geometry.h"
#include "HCI.h"
#include "MapGrid.h"
#include "Objects.h"
#include "RayCast.h"
#include "ScriptExtern.h"
#include "LegacyAudio.h"
#include "audio_id.h"
#include "map.h"
#include "multiplay.h"
#include "structure.h"

// accuracy for the height gradient
#define GRAD_MUL	10000

// decay constant for the power of sensors/ecms
#define POWER_DECAY		10

// maximum radius of an object
#define MAX_OBJRADIUS	(TILE_UNITS*2)

// maximum number of objects to test against a ray
#define MAX_RAYTEST		100
// List of objects that could intersect a ray
static BASE_OBJECT* apsTestObjects[MAX_RAYTEST];
static int32_t numTestObjects = 0;

// maximum number of objects intersecting a ray
#define MAX_RAYOBJ		20
// list of objects intersecting a ray and the distance to them
static BASE_OBJECT* apsRayObjects[MAX_RAYOBJ];
static int32_t aRayObjDist[MAX_RAYOBJ];
static int32_t numRayObjects = 0;
// which object is being considered by the callback
static int32_t currObj;

// rate to change visibility level
#define VIS_LEVEL_INC		(255*2)
#define VIS_LEVEL_DEC		50
// fractional accumulator of how much to change visibility this frame
static FRACT visLevelIncAcc, visLevelDecAcc;
// integer amount to change visiblility this turn
static int32_t visLevelInc, visLevelDec;

// percentage of power over which objects start to be visible
#define VIS_LEVEL_START		100
#define VIS_LEVEL_RANGE		60

// maximum possible sensor power
#define MAX_SENSOR_POWER	10000

// the last sensor power to see an object - used by process visibility
// to avoid having to recalculate it


// whether a side has seen a unit on another side yet

/* Get all the objects that might intersect a ray.
 * Do not include psSource in the list as the ray comes from it
 */
void visGetTestObjects(int32_t x1, int32_t y1, int32_t x2, int32_t y2, BASE_OBJECT* psSource, BASE_OBJECT* psTarget);

/* Get the objects in the apsTestObjects array that intersect a ray */
void visGetRayObjects(int32_t x1, int32_t y1, int32_t x2, int32_t y2);

void setUnderTilesVis(BASE_OBJECT* psObj, uint32_t player);

/* Variables for the visibility callback */
static int32_t rayPlayer;				// The player the ray is being cast for
static int32_t startH;					// The height at the view point
static int32_t currG;					// The current obscuring gradient
static int32_t lastH, lastD;			// The last height and distance
static bool rayStart;				// Whether this is the first point on the ray
static int32_t tarDist;				// The distance to the ray target
static bool blockingWall;			// Whether walls block line of sight
static int32_t finalX, finalY;			// The final tile of the ray cast
static int32_t numWalls;				// Whether the LOS has hit a wall
static int32_t wallX, wallY;			// the position of a wall if it is on the LOS

// initialise the visibility stuff
bool visInitialize(void)
{
  visLevelIncAcc = MAKEFRACT(0);
  visLevelDecAcc = MAKEFRACT(0);
  visLevelInc = 0;
  visLevelDec = 0;

  return true;
}

// update the visibility change levels
void visUpdateLevel(void)
{
  visLevelIncAcc += FRACTmul(MAKEFRACT(frameTime), FRACTCONST(VIS_LEVEL_INC,GAME_TICKS_PER_SEC));
  visLevelInc = MAKEINT(visLevelIncAcc);
  visLevelIncAcc -= MAKEFRACT(visLevelInc);
  visLevelDecAcc += FRACTmul(MAKEFRACT(frameTime), FRACTCONST(VIS_LEVEL_DEC,GAME_TICKS_PER_SEC));
  visLevelDec = MAKEINT(visLevelDecAcc);
  visLevelDecAcc -= MAKEFRACT(visLevelDec);
}

/* Return the radius a base object covers on the map */
static int32_t visObjRadius(BASE_OBJECT* psObject)
{
  int32_t radius;

  switch (psObject->type)
  {
    case OBJ_DROID:
      radius = psObject->sDisplay.imd->radius;
      break;
    case OBJ_STRUCTURE:
      radius = psObject->sDisplay.imd->radius;
      break;
    case OBJ_FEATURE:
      radius = psObject->sDisplay.imd->radius;
      break;
    default: ASSERT_TEXT(false,"visObjRadius: unknown object type");
      radius = 0;
      break;
  }

  return radius;
}

static int32_t visObjHeight(BASE_OBJECT* psObject)
{
  int32_t height;

  switch (psObject->type)
  {
    case OBJ_DROID:
      height = 80;

      break;
    case OBJ_STRUCTURE:
      height = psObject->sDisplay.imd->ymax;
      break;
    case OBJ_FEATURE:
      height = psObject->sDisplay.imd->ymax;
      break;
    default: ASSERT_TEXT(false,"visObjHeight: unknown object type");
      height = 0;
      break;
  }

  return height;
}

/* The terrain revealing ray callback */
static bool rayTerrainCallback(int32_t x, int32_t y, int32_t dist)
{
  int32_t newH, newG;		// The new gradient
  MAPTILE* psTile;

  ASSERT_TEXT(x >= 0 && x < (static_cast<int32_t>(mapWidth) << TILE_SHIFT) && y >= 0 && y < (static_cast<int32_t>(mapHeight) << TILE_SHIFT),
           "rayTerrainCallback: coords off map");

  psTile = mapTile(x >> TILE_SHIFT, y >> TILE_SHIFT);


  /* Not true visibility - done on sensor range */

  if (dist == 0)
  {	//Complete hack PD.. John what should happen if dist is 0 ???
    DebugTrace("rayTerrainCallback: dist == 0, will divide by zero\n");
    dist = 1;
  }

  newH = psTile->height * ELEVATION_SCALE;
  newG = (newH - startH) * GRAD_MUL / dist;
  if (newG >= currG)
  {
    currG = newG;

    SET_TILE_VISIBLE(rayPlayer, psTile);
    if (rayPlayer == selectedPlayer && !bDisplaySensorRange)
      psTile->inRange = UINT8_MAX;

    // new - ask alex M
    if ((selectedPlayer != rayPlayer) && (bMultiPlayer && game.type == TEAMPLAY && aiCheckAlliances(selectedPlayer, rayPlayer)))
      SET_TILE_VISIBLE(selectedPlayer, psTile);

    // new - ask Alex M
    /* Not true visibility - done on sensor range */
    if (getRevealStatus())
      if ((static_cast<uint32_t>(rayPlayer) == selectedPlayer) ||
        // new - ask AM
        (bMultiPlayer && game.type == TEAMPLAY && aiCheckAlliances(selectedPlayer, rayPlayer)) // can see opponent moving
          // new - ask AM
      )
        avInformOfChange(x >> TILE_SHIFT, y >> TILE_SHIFT);

  }

  return true;
}

/* The los ray callback */
static bool rayLOSCallback(int32_t x, int32_t y, int32_t dist)
{
  int32_t newG;		// The new gradient

  int32_t distSq;
  int32_t tileX, tileY;
  MAPTILE* psTile;

  ASSERT_TEXT(x >= 0 && x < (static_cast<int32_t>(mapWidth) << TILE_SHIFT) && y >= 0 && y < (static_cast<int32_t>(mapHeight) << TILE_SHIFT),
           "rayLOSCallback: coords off map");

  /*	if(dist == 0) {	//Complete hack PD.. John what should happen if dist is 0 ???
  #ifdef _WIN32
      DBPRINTF(("rayTerrainCallback: dist == 0, will divide by zero\n"));
  #endif
      dist = 1;
    }*/

  distSq = dist * dist;

  if (rayStart)
    rayStart = false;
  else
  {
    // see if the ray hit an object on the last tile
    /*		if (currObj < numRayObjects &&
          distSq > aRayObjDist[currObj])
        {
          lastH += visObjHeight(apsRayObjects[currObj]);
          currObj += 1;
        }*/

    // Calculate the current LOS gradient
    newG = (lastH - startH) * GRAD_MUL / lastD;
    if (newG >= currG)
      currG = newG;
  }

  // See if the ray has reached the target
  if (distSq >= tarDist)
    return false;
  // Store the height at this tile for next time round


  tileX = x >> TILE_SHIFT;
  tileY = y >> TILE_SHIFT;

  if (blockingWall && !((tileX == finalX) && (tileY == finalY)))
  {
    psTile = mapTile(x >> TILE_SHIFT, y >> TILE_SHIFT);
    if ((psTile->tileInfoBits & BITS_WALL) && !TILE_HAS_SMALLSTRUCTURE(psTile))
    {
      lastH = 2 * UINT8_MAX * ELEVATION_SCALE;

      numWalls += 1;
      wallX = x;
      wallY = y;

    }
    else
      lastH = map_Height(static_cast<uint32_t>(x), static_cast<uint32_t>(y));
  }
  else
    lastH = map_Height(static_cast<uint32_t>(x), static_cast<uint32_t>(y));
  lastD = dist;

  return true;
}

#define VTRAYSTEP	(NUM_RAYS/120)




// Call this once per game cycle to update visible terrain ray angle when spreading processor
// load.
//
void visTilesUpdateLoadSpread(void)
{
}

#define	DUPF_SCANTERRAIN 0x01

bool visTilesPending(BASE_OBJECT* psObj)
{
  ASSERT_TEXT(psObj->type == OBJ_DROID,"visTilesPending : Only implemented for droids");

  return (((DROID*)psObj)->updateFlags & DUPF_SCANTERRAIN);
}

/* Check which tiles can be seen by an object */
void visTilesUpdate(BASE_OBJECT* psObj, bool SpreadLoad)
{
  int32_t range;
  int32_t ray;

  // Get the sensor Range and power
  switch (psObj->type)
  {
    case OBJ_DROID:	// Done whenever a droid is built or moves to a new tile.
      range = ((DROID*)psObj)->sensorRange;
      break;
    case OBJ_STRUCTURE:	// Only done when structure initialy built.
      ASSERT_TEXT(SpreadLoad == false,"visTilesUpdate : Can only spread load for droids");	// can't spread load for structures.
      range = ((STRUCTURE*)psObj)->sensorRange;
      break;
    default: Fatal("visTilesUpdate: visibility checking is only implemented for" "units and structures");
      return;
  }

  rayPlayer = psObj->player;

  if (SpreadLoad)
  {
    // Just do 4 rays at right angles.

    auto psDroid = (DROID*)psObj;
    int32_t currRayAng;

    if ((psDroid->updateFlags & DUPF_SCANTERRAIN) == 0)
    {
      psDroid->currRayAng = 0;
      psDroid->updateFlags |= DUPF_SCANTERRAIN;
    }

    currRayAng = static_cast<int32_t>(psDroid->currRayAng);

    // Cast the rays from the viewer
    startH = psObj->z + visObjHeight(psObj);
    currG = -UINT8_MAX * GRAD_MUL;
    rayCast(psObj->x, psObj->y, currRayAng, range, rayTerrainCallback);

    startH = psObj->z + visObjHeight(psObj);
    currG = -UINT8_MAX * GRAD_MUL;
    rayCast(psObj->x, psObj->y, (currRayAng + (NUM_RAYS / 4)) % 360, range, rayTerrainCallback);

    startH = psObj->z + visObjHeight(psObj);
    currG = -UINT8_MAX * GRAD_MUL;
    rayCast(psObj->x, psObj->y, (currRayAng + (NUM_RAYS / 2)) % 360, range, rayTerrainCallback);

    startH = psObj->z + visObjHeight(psObj);
    currG = -UINT8_MAX * GRAD_MUL;
    rayCast(psObj->x, psObj->y, (currRayAng + (NUM_RAYS / 2) + (NUM_RAYS / 4)) % 360, range, rayTerrainCallback);

    psDroid->currRayAng += VTRAYSTEP;

    if (psDroid->currRayAng >= (NUM_RAYS / 4))
    {
      psDroid->currRayAng = 0;
      psDroid->updateFlags &= ~DUPF_SCANTERRAIN;

    }
  }
  else
  // Do the whole circle.
    for (ray = 0; ray < NUM_RAYS; ray += NUM_RAYS / 80)
    {
      // initialise the callback variables
      /*		startH = (mapTile(psObj->x >> TILE_SHIFT,psObj->y >> TILE_SHIFT)->height)
						* ELEVATION_SCALE;*/
      startH = psObj->z + visObjHeight(psObj);
      currG = -UINT8_MAX * GRAD_MUL;

      // Cast the rays from the viewer
      rayCast(psObj->x, psObj->y, ray, range, rayTerrainCallback);
    }
}

/* Check whether psViewer can see psTarget.
 * psViewer should be an object that has some form of sensor,
 * currently droids and structures.
 * psTarget can be any type of BASE_OBJECT (e.g. a tree).
 * struckBlock controls whether structures block LOS
 */
//BOOL visibleObjectBlock(BASE_OBJECT *psViewer, BASE_OBJECT *psTarget, BOOL structBlock)
bool visibleObject(BASE_OBJECT* psViewer, BASE_OBJECT* psTarget)
{
  int32_t x, y, ray;
  int32_t xdiff, ydiff, rangeSquared;
  int32_t range;
  uint32_t senPower, ecmPower;
  int32_t tarG, top;
  STRUCTURE* psStruct;

  /* Get the sensor Range and power */
  switch (psViewer->type)
  {
    case OBJ_DROID:
      range = ((DROID*)psViewer)->sensorRange;
      senPower = ((DROID*)psViewer)->sensorPower;
      if (((DROID*)psViewer)->droidType == DROID_COMMAND)
        range = 3 * range / 2;
      break;
    case OBJ_STRUCTURE:
      psStruct = (STRUCTURE*)psViewer;

    // a structure that is being built cannot see anything
      if (psStruct->status != SS_BUILT)
        return false;

      if ((psStruct->pStructureType->type == REF_WALL) || (psStruct->pStructureType->type == REF_WALLCORNER))
        return false;

      if ((structCBSensor((STRUCTURE*)psViewer) || structVTOLCBSensor((STRUCTURE*)psViewer)) && ((STRUCTURE*)psViewer)->psTarget == psTarget)
        // if a unit is targetted by a counter battery sensor
        // it is automatically seen

        return true;

      range = ((STRUCTURE*)psViewer)->sensorRange;
      senPower = ((STRUCTURE*)psViewer)->sensorPower;

    // increase the sensor range for AA sites
    // AA sites are defensive structures that can only shoot in the air
      if ((psStruct->pStructureType->type == REF_DEFENSE) && (asWeaponStats[psStruct->asWeaps[0].nStat].surfaceToAir == SHOOT_IN_AIR))
        range = 3 * range / 2;

      break;
    default: Fatal("visibleObject: visibility checking is only implemented for" "units and structures");
      return false;
      break;
  }

  /* Get the target's ecm power (if it has one)
   * or that of a nearby ECM droid.
   */
  switch (psTarget->type)
  {
    case OBJ_DROID:
      ecmPower = ((DROID*)psTarget)->ECMMod;
      break;
    case OBJ_STRUCTURE:
      ecmPower = ((STRUCTURE*)psTarget)->ecmPower;
      range = 4 * range / 3;
      break;
    default:
      /* No ecm so zero power */
      ecmPower = 0;
      break;
  }

  // fix to see units and structures of your ally in teamplay mode
  /*
  if(bMultiPlayer && game.type == TEAMPLAY && aiCheckAlliances(psViewer->player,psTarget->player))
  {
    if( (psViewer->type == OBJ_DROID) || (psViewer->type == OBJ_STRUCTURE) )
      {
        if( (psTarget->type == OBJ_DROID) || (psTarget->type == OBJ_STRUCTURE) )
        {
          return(TRUE);	
        }
      }
  }
  */

  /* First see if the target is in sensor range */
  x = static_cast<int32_t>(psViewer->x);
  xdiff = x - static_cast<int32_t>(psTarget->x);
  if (xdiff < 0)
    xdiff = -xdiff;
  if (xdiff > range)
    // too far away, reject
    return false;

  y = static_cast<int32_t>(psViewer->y);
  ydiff = y - static_cast<int32_t>(psTarget->y);
  if (ydiff < 0)
    ydiff = -ydiff;
  if (ydiff > range)
    // too far away, reject
    return false;

  rangeSquared = xdiff * xdiff + ydiff * ydiff;
  if (rangeSquared > (range * range))
    /* Out of sensor range */
    return false;

  if (rangeSquared == 0)
    // Should never be on top of each other, but ...
    return true;

  // initialise the callback variables
  startH = psViewer->z;
  startH += visObjHeight(psViewer);
  currG = -UINT8_MAX * GRAD_MUL * ELEVATION_SCALE;
  tarDist = rangeSquared;
  rayStart = true;
  currObj = 0;
  ray = NUM_RAYS - 1 - calcDirection(psViewer->x, psViewer->y, psTarget->x, psTarget->y);
  finalX = psTarget->x >> TILE_SHIFT;
  finalY = psTarget->y >> TILE_SHIFT;

  {
    // don't check for any objects intersecting the ray
    numRayObjects = 0;
  }

  // Cast a ray from the viewer to the target
  rayCast(x, y, ray, range, rayLOSCallback);

  // See if the target can be seen
  top = (static_cast<int32_t>(psTarget->z) + visObjHeight(psTarget) - startH);
  //	tarG = (top*top) * GRAD_MUL / rangeSquared;
  //	if (top < 0)
  //	{
  //		tarG = - tarG;
  //	}
  tarG = top * GRAD_MUL / lastD;

  return tarG >= currG;
}

// Do visibility check, but with walls completely blocking LOS.
bool visibleObjWallBlock(BASE_OBJECT* psViewer, BASE_OBJECT* psTarget)
{
  bool result;

  blockingWall = true;
  result = visibleObject(psViewer, psTarget);
  blockingWall = false;

  return result;
}

// Find the wall that is blocking LOS to a target (if any)
bool visGetBlockingWall(BASE_OBJECT* psViewer, BASE_OBJECT* psTarget, STRUCTURE** ppsWall)
{
  int32_t tileX, tileY, player;
  STRUCTURE* psWall;

  blockingWall = true;
  numWalls = 0;
  visibleObject(psViewer, psTarget);
  blockingWall = false;

  // see if there was a wall in the way
  psWall = nullptr;
  if (numWalls == 1)
  {
    tileX = wallX >> TILE_SHIFT;
    tileY = wallY >> TILE_SHIFT;
    for (player = 0; player < MAX_PLAYERS; player += 1)
      for (STRUCTURE* psCurr : apsStructLists[player])
        if (((psCurr->x >> TILE_SHIFT) == tileX) && ((psCurr->y >> TILE_SHIFT) == tileY))
        {
          psWall = psCurr;
          goto found;
        }
  }

found: *ppsWall = psWall;

  return psWall != nullptr;
}

/* Check whether psViewer can see psTarget.
 * psViewer should be an object that has some form of sensor,
 * currently droids and structures.
 * psTarget can be any type of BASE_OBJECT (e.g. a tree).
 */
/*BOOL visibleObject(BASE_OBJECT *psViewer, BASE_OBJECT *psTarget)
{
	BOOL	structBlock;

	switch (psTarget->type)
	{
	case OBJ_DROID:
		structBlock = FALSE;
//		structBlock = TRUE;
		break;
	default:
		structBlock = FALSE;
		break;
	}

	return visibleObjectBlock(psViewer,psTarget, structBlock);
}*/

/*BOOL	blockingTile(UDWORD x, UDWORD y)
{
	TILE	*psTile;

	// get a pointer to the tile 
	psTile = mapTile(x,y);

	// Is it anything other than grass or sand? 
	if (psTile->type != TER_GRASS && psTile->type!=TER_SAND)
		return(TRUE);
	else
		return(FALSE);
}*/

//#ifdef _WIN32
//
//void processVisibility(BASE_OBJECT *psObj)
//{
//	processVis(psObj);
//}
//
//#else
//
//
//void processVisibility(BASE_OBJECT *psObj)
//{
//	static BASE_OBJECT *psTmpObj;
//
//	// Stack in the DCache.
//	psTmpObj = psObj;
//	SetSpDCache();
//	processVis(psTmpObj);
//	SetSpNormal();
//}
//
//#endif
//
//
/* Find out what can see this object */
void processVisibility(BASE_OBJECT* psObj)
{
  //	DROID		*psCount;
  DROID* psDroid;
  STRUCTURE* psBuilding;
  uint32_t i, maxPower, ecmPoints;
  //	UDWORD		currPower;
  ECM_STATS* psECMStats;
  bool prevVis[MAX_PLAYERS], currVis[MAX_PLAYERS];
  //	SDWORD		maxSensor[MAX_PLAYERS];
  int32_t visLevel;
  //	SDWORD		powerRatio;
  BASE_OBJECT* psViewer;
  //	BOOL		changed;
  MESSAGE* psMessage;
  uint32_t player, ally;

  // calculate the ecm power for the object based on other ECM's in the area

  maxPower = 0;

  // set the current ecm power
  switch (psObj->type)
  {
    case OBJ_DROID:
      psDroid = (DROID*)psObj;
      psECMStats = &asECMStats[psDroid->asBits[COMP_ECM].nStat];
      ecmPoints = ecmPower(psECMStats, psDroid->player);
    //if (psECMStats->power < maxPower)
      if (ecmPoints < maxPower)
        psDroid->ECMMod = maxPower;
      else
      {
        //psDroid->ECMMod = psECMStats->power;
        psDroid->ECMMod = ecmPoints;
        maxPower = psDroid->ECMMod;
      }
      break;
    case OBJ_STRUCTURE:
      psBuilding = (STRUCTURE*)psObj;
      psECMStats = psBuilding->pStructureType->pECM;
      if (psECMStats && psECMStats->power > maxPower)
        psBuilding->ecmPower = static_cast<uint16_t>(psECMStats->power);
      else
      {
        psBuilding->ecmPower = static_cast<uint16_t>(maxPower);
        maxPower = psBuilding->ecmPower;
      }
      break;
    case OBJ_FEATURE: default:
      // no ecm's on features
      break;
  }

  // initialise the visibility array
  for (i = 0; i < MAX_PLAYERS; i++)
    prevVis[i] = psObj->visible[i] != 0;
  if (psObj->type == OBJ_DROID)
  {
    memset(currVis, 0, sizeof(bool) * MAX_PLAYERS);

    // one can trivially see oneself
    currVis[psObj->player] = true;
  }
  else
    memcpy(currVis, prevVis, sizeof(bool) * MAX_PLAYERS);

  // get all the objects from the grid the droid is in

  gridStartIterate(psObj->x, psObj->y);

  // Fix for ally vis
  if (bMultiPlayer && (game.type == TEAMPLAY))
    for (player = 0; player < MAX_PLAYERS; player++)
      if (player != psObj->player)
        if (aiCheckAlliances(player, psObj->player))
          currVis[player] = true;

  //if a player has a SAT_UPLINK structure, they can see everything!
  for (player = 0; player < MAX_PLAYERS; player++)
    if (getSatUplinkExists(player))
    {
      currVis[player] = true;
      if (psObj->visible[player] == 0)
        psObj->visible[player] = 1;
    }

  int dbgViewers = 0, dbgSelViewers = 0;  // (DX12 diagnostics)
  psViewer = gridIterate();
  while (psViewer != nullptr)
  {
    ++dbgViewers;
    if (psViewer->type != OBJ_FEATURE && psViewer->player == selectedPlayer)
      ++dbgSelViewers;
    // If we've got ranged line of sight...
    if ((psViewer->type != OBJ_FEATURE) && !currVis[psViewer->player] && visibleObject(psViewer, psObj))
    {
      // Tell system that this side can see this object 
      currVis[psViewer->player] = true;
      if (!prevVis[psViewer->player])
      {
        if (psObj->visible[psViewer->player] == 0)
          psObj->visible[psViewer->player] = 1;
        clustObjectSeen(psObj, psViewer);
      }
    }

    psViewer = gridIterate();
  }

  // jiggle the visibility for team play
  if (bMultiPlayer && (game.type == TEAMPLAY))
    for (player = 0; player < MAX_PLAYERS; player++)
      for (ally = 0; ally < MAX_PLAYERS; ally ++)
        if (currVis[player] && aiCheckAlliances(player, ally))
          currVis[ally] = true;

  // (DX12 diagnostics) why enemy droids never become visible to the player:
  // gridViewers = objects the grid returned near this droid; selViewers =
  // how many of them belong to the player; currVis = whether processVisibility
  // concluded the player can see it.
  if (psObj->type == OBJ_DROID && psObj->player != selectedPlayer)
  {
    static uint32_t s_dbgVis = 0;
    if ((s_dbgVis++ % 64) == 0)
      DebugTrace("procVis: player={} gridViewers={} selViewers={} currVis[sel]={} vis[sel]={}\n",
                 static_cast<int>(psObj->player), dbgViewers, dbgSelViewers,
                 currVis[selectedPlayer] ? 1 : 0,
                 static_cast<int>(psObj->visible[selectedPlayer]));
  }

  // update the visibility levels
  for (i = 0; i < MAX_PLAYERS; i++)
  {
    if (i == psObj->player)
    {
      psObj->visible[i] = UINT8_MAX;
      continue;
    }

    visLevel = 0;
    if (currVis[i])
      visLevel = UINT8_MAX;

    if ((visLevel < psObj->visible[i]) && (psObj->type == OBJ_DROID))
    {
      if (psObj->visible[i] <= visLevelDec)
        psObj->visible[i] = 0;
      else
        psObj->visible[i] = static_cast<uint8_t>(psObj->visible[i] - visLevelDec);
    }
    else if (visLevel > psObj->visible[i])
    {
      if (psObj->visible[i] + visLevelInc >= UINT8_MAX)
        psObj->visible[i] = UINT8_MAX;
      else
        psObj->visible[i] = static_cast<uint8_t>(psObj->visible[i] + visLevelInc);
    }
  }

  // if a structure has just become visible set the tile flags
  if (psObj->type == OBJ_STRUCTURE && !prevVis[selectedPlayer] && psObj->visible[selectedPlayer])
    setStructTileDraw((STRUCTURE*)psObj);

  /* Make sure all tiles under a feature/structure become visible when you see it */
  for (i = 0; i < MAX_PLAYERS; i++)
    if ((psObj->type == OBJ_STRUCTURE || psObj->type == OBJ_FEATURE) && (!prevVis[i] && psObj->visible[i]))
      setUnderTilesVis(psObj, i);

  // if a feature has just become visible set the tile flags
  if (psObj->type == OBJ_FEATURE && !prevVis[selectedPlayer] && psObj->visible[selectedPlayer])
  {
    setFeatTileDraw((FEATURE*)psObj);
    /*if this is an oil resource we want to add a proximity message for 
    the selected Player - if there isn't an Resource Extractor on it*/
    if (((FEATURE*)psObj)->psStats->subType == FEAT_OIL_RESOURCE)
      if (!TILE_HAS_STRUCTURE(mapTile(psObj->x >> TILE_SHIFT, psObj->y >> TILE_SHIFT)))
      {
        psMessage = addMessage(MSG_PROXIMITY, true, selectedPlayer);
        if (psMessage)
          psMessage->pViewData = (MSG_VIEWDATA*)psObj;
        if (!bInTutorial)
          //play message to indicate been seen
          audio_QueueTrackPos(ID_SOUND_RESOURCE_HERE, psObj->x, psObj->y, psObj->z);
      }

    if (((FEATURE*)psObj)->psStats->subType == FEAT_GEN_ARTE)
    {
      psMessage = addMessage(MSG_PROXIMITY, true, selectedPlayer);
      if (psMessage)
        psMessage->pViewData = (MSG_VIEWDATA*)psObj;
      if (!bInTutorial)
        //play message to indicate been seen
        audio_QueueTrackPos(ID_SOUND_ARTEFACT_DISC, psObj->x, psObj->y, psObj->z);
    }
  }
}

void setUnderTilesVis(BASE_OBJECT* psObj, uint32_t player)
{
  uint32_t i, j;
  uint32_t mapX, mapY, width, breadth;
  FEATURE* psFeature;
  STRUCTURE* psStructure;
  FEATURE_STATS* psStats;
  MAPTILE* psTile;

  if (psObj->type == OBJ_FEATURE)
  {
    psFeature = (FEATURE*)psObj;
    psStats = psFeature->psStats;
    width = psStats->baseWidth;
    breadth = psStats->baseBreadth;
    mapX = (psFeature->x - width * TILE_UNITS / 2) >> TILE_SHIFT;
    mapY = (psFeature->y - breadth * TILE_UNITS / 2) >> TILE_SHIFT;
  }
  else
  {
    /* Must be a structure */
    psStructure = (STRUCTURE*)psObj;
    width = psStructure->pStructureType->baseWidth;
    breadth = psStructure->pStructureType->baseBreadth;
    mapX = (psStructure->x - width * TILE_UNITS / 2) >> TILE_SHIFT;
    mapY = (psStructure->y - breadth * TILE_UNITS / 2) >> TILE_SHIFT;
  }

  for (i = 0; i < width; i++)
    for (j = 0; j < breadth; j++)
    {
      /* Slow fade up */
      if (getRevealStatus())
        if (player == selectedPlayer)
          avInformOfChange(mapX + i, mapY + j);
      psTile = mapTile(mapX + i, mapY + j);
      SET_TILE_VISIBLE(player, psTile);
    }
}

/* Get all the objects that might intersect a ray.
 * Do not include psSource in the list as the ray comes from it
 */
void visGetTestObjects(int32_t x1, int32_t y1, int32_t x2, int32_t y2, BASE_OBJECT* psSource, BASE_OBJECT* psTarget)
{
  int32_t player; //, bx1,by1, bx2,by2;
  int32_t radius;
  BASE_OBJECT* psObj;

  // find the structures
  numTestObjects = 0;
  for (player = 0; player < MAX_PLAYERS; player++)
    for (STRUCTURE* psStructObj : apsStructLists[player])
    {
      psObj = (BASE_OBJECT*)psStructObj;
      radius = visObjRadius(psObj);
      if (((static_cast<int32_t>(psObj->x) + radius) >= x1) && ((static_cast<int32_t>(psObj->x) - radius) <= x2) && ((static_cast<int32_t>(psObj->y) +
        radius) >= y1) && ((static_cast<int32_t>(psObj->y) - radius) <= y2) && psObj != psSource && psObj != psTarget && numTestObjects < MAX_RAYTEST)
        apsTestObjects[numTestObjects++] = psObj;
    }

  // find the features
  for (FEATURE* psFeatObj : apsFeatureLists[0])
  {
    psObj = (BASE_OBJECT*)psFeatObj;
    radius = visObjRadius(psObj);
    if (((static_cast<int32_t>(psObj->x) + radius) >= x1) && ((static_cast<int32_t>(psObj->x) - radius) <= x2) && ((static_cast<int32_t>(psObj->y) +
      radius) >= y1) && ((static_cast<int32_t>(psObj->y) - radius) <= y2) && psObj != psSource && psObj != psTarget && numTestObjects < MAX_RAYTEST)
      apsTestObjects[numTestObjects++] = psObj;
  }
}

/* Get the objects in the apsTestObjects array that intersect a ray */
void visGetRayObjects(int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
  BASE_OBJECT* apsObjs[MAX_RAYOBJ];
  int32_t aObjDist[MAX_RAYOBJ];
  BASE_OBJECT* psObj;
  int32_t i, j, x, y, dist, xdiff, ydiff, furthest = 0;

  // find the objects that intersect the ray
  numRayObjects = 0;
  for (i = 0; i < numTestObjects; i++)
  {
    psObj = apsTestObjects[i];
    x = static_cast<int32_t>(psObj->x);
    y = static_cast<int32_t>(psObj->y);
    dist = rayPointDist(x1, y1, x2, y2, x, y);
    if (dist < visObjRadius(psObj) && numRayObjects < MAX_RAYOBJ)
    {
      // object intersects ray, calc squared distance
      xdiff = x - x1;
      ydiff = y - y1;
      aObjDist[numRayObjects] = xdiff * xdiff + ydiff * ydiff - dist * dist;
      apsObjs[numRayObjects] = psObj;
      numRayObjects += 1;
    }
  }

  // reorder the objects on distance
  for (i = 0; i < numRayObjects; i++)
  {
    dist = INT32_MAX;
#ifdef _DEBUG
    furthest = -1;
#else
		furthest = 0;
#endif
    for (j = 0; j < numRayObjects; j++)
      if (aObjDist[j] < dist)
      {
        furthest = j;
        dist = aObjDist[j];
      }
    ASSERT_TEXT(furthest != -1, "visGetRayObjects: reordering failed");

    apsRayObjects[i] = apsObjs[furthest];
    aRayObjDist[i] = aObjDist[furthest];
    aObjDist[furthest] = INT32_MAX;
  }
}

// calculate the power at a given distance from a sensor/ecm
/*UDWORD visCalcPower(UDWORD x1,UDWORD y1, UDWORD x2,UDWORD y2, UDWORD power, UDWORD range)
{
	SDWORD	xdiff,ydiff;
	SDWORD	distSq,rangeSq, powerBoost;
	UDWORD	finalPower;
//	SDWORD	dist, absx,absy;

	xdiff = (SDWORD)x1 - (SDWORD)x2;
	ydiff = (SDWORD)y1 - (SDWORD)y2;
	distSq = xdiff*xdiff + ydiff*ydiff;
	rangeSq = (SDWORD)(range*range);
//	absx = fabs(xdiff);
//	absy = fabs(ydiff);
//	dist = absx > absy ? absx + absy/2 : absx/2 + absy;

//	if (dist >= range)
//	{
//		finalPower = 0;
//	}
//	else
//	{
//		finalPower = power - power * dist / range;
//	}

	if (distSq > rangeSq)
	{
		finalPower = 0;
	}
	else
	{
		// increase the power -> will be bigger than power for some of range
//		powerBoost = 3 * power / 2;
		powerBoost = power;
		finalPower = (UDWORD)(powerBoost - powerBoost * distSq / rangeSq);
		// bring the power lower than max power
		if (finalPower > power)
		{
			finalPower = power;
		}
	}

	return finalPower;
}*/

////////////////////////////////////////////////////////////////////
// alexl's sensor range.

bool bDisplaySensorRange;

void startSensorDisplay()
{
  MAPTILE* psTile;
  uint32_t x;
  //	SDWORD		range;
  //	SDWORD		ray;

  // clear each sensor bit.
  psTile = psMapTiles;
  for (x = 0; x < static_cast<int32_t>(mapWidth * mapHeight); x += 1)
  {
    psTile->inRange = 0;
    psTile += 1;
  }

  // process the sensor range of all droids/structs.

  // units.
  for (DROID* psDroid : apsDroidLists[selectedPlayer])
    //		range = psDroid->sensorRange;
    //		for(ray=0; ray < NUM_RAYS; ray += NUM_RAYS/80)
    //		{
    //			startH = psDroid->z + visObjHeight((BASE_OBJECT*)psDroid);// initialise the callback variables //rayTerrainCallback
    //			currG = -UBYTE_MAX * GRAD_MUL;	// Cast the rays from the viewer	
    visTilesUpdate((BASE_OBJECT*)psDroid,false);
  //			rayCast(psDroid->x,psDroid->y,ray, range, rayTerrainCallback);
  //		}
  // structs.
  for (STRUCTURE* psStruct : apsStructLists[selectedPlayer])
    if (psStruct->pStructureType->type != REF_WALL && psStruct->pStructureType->type != REF_WALLCORNER)
      visTilesUpdate((BASE_OBJECT*)psStruct,false);

  // set the display flag for the tiledraw er.
  bDisplaySensorRange = true;
}

void stopSensorDisplay()
{
  // set the display flag off.
  bDisplaySensorRange = false;
}
