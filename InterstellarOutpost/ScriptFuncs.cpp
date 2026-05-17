#include "pch.h"
#include <vector>
#include "ScriptFuncs.h"
#include "Cluster.h"
#include "Effects.h"
#include "FindPath.h"
#include "FrontEnd.h"
#include "GTime.h"
#include "Gateway.h"
#include "Geometry.h"
#include "Group.h"
#include "HCI.h"
#include "IntelMap.h"
#include "Loop.h"
#include "Message.h"
#include "Mission.h"
#include "Objects.h"
#include "Radar.h"
#include "Script.h"
#include "ScriptExtern.h"
#include "ScriptTabs.h"
#include "Stack.h"
#include "Transporter.h"
#include "Visibility.h"
#include "Widget.h"
#include "atmos.h"
#include "LegacyAudio.h"
#include "audio_id.h"
#include "component.h"
#include "console.h"
#include "display.h"
#include "display3d.h"
#include "fpath.h"
#include "levels.h"
#include "lighting.h"
#include "map.h"
#include "multigifts.h"
#include "multilimit.h"
#include "multiplay.h"
#include "orderDef.h"
#include "Renderer.h"    // New unified API
#include "player.h"
#include "power.h"
#include "projectile.h"
#include "research.h"
#include "structure.h"
#include "warzoneConfig.h"
#include "wrappers.h"

// If this is defined then check max number of units not reached before adding more.
#define SCRIPT_CHECK_MAX_UNITS

bool structHasModule(STRUCTURE* psStruct);

/******************************************************************************************/
/*                 Check for objects in areas                                             */

// build a snapshot vector of BASE_OBJECT* from an object list
template <typename T>
static std::vector<BASE_OBJECT*> objectListSnapshot(ObjectList<T>& list)
{
  std::vector<BASE_OBJECT*> result;
  for (T* p : list)
    result.push_back((BASE_OBJECT*)p);
  return result;
}

// check for a base object being in range of a point
bool objectInRange(const std::vector<BASE_OBJECT*>& objList, int32_t x, int32_t y, int32_t range)
{
  // See if there is a droid in range
  int32_t rangeSq = range * range;
  for (BASE_OBJECT* psCurr : objList)
  {
    // skip partially build structures
    if ((psCurr->type == OBJ_STRUCTURE) && (((STRUCTURE*)psCurr)->status != SS_BUILT))
      continue;

    // skip flying vtols
    if ((psCurr->type == OBJ_DROID) && vtolDroid((DROID*)psCurr) && ((DROID*)psCurr)->sMove.Status != MOVEINACTIVE)
      continue;

    int32_t xdiff = static_cast<int32_t>(psCurr->x) - x;
    int32_t ydiff = static_cast<int32_t>(psCurr->y) - y;
    if (xdiff * xdiff + ydiff * ydiff < rangeSq)
      return true;
  }

  return false;
}

// Check for any player object being within a certain range of a position
bool scrObjectInRange(void)
{
  int32_t range, player, x, y;

  if (!stackPopParams(4, VAL_INT, &player, VAL_INT, &x, VAL_INT, &y, VAL_INT, &range))
    return false;

  if (player < 0 || player >= MAX_PLAYERS)
  {
    Fatal("scrObjectInRange: invalid player number");
  }

  bool found = objectInRange(objectListSnapshot(apsDroidLists[player]), x, y, range) || objectInRange(objectListSnapshot(apsStructLists[player]), x, y, range);

  if (!stackPushResult(VAL_BOOL, found))
    return false;

  return true;
}

// Check for a droid being within a certain range of a position
bool scrDroidInRange(void)
{
  int32_t range, player, x, y;

  if (!stackPopParams(4, VAL_INT, &player, VAL_INT, &x, VAL_INT, &y, VAL_INT, &range))
    return false;

  if (player < 0 || player >= MAX_PLAYERS)
  {
    Fatal("scrUnitInRange: invalid player number");
    return false;
  }

  bool found = objectInRange(objectListSnapshot(apsDroidLists[player]), x, y, range);

  if (!stackPushResult(VAL_BOOL, found))
    return false;

  return true;
}

// Check for a struct being within a certain range of a position
bool scrStructInRange(void)
{
  int32_t range, player, x, y;

  if (!stackPopParams(4, VAL_INT, &player, VAL_INT, &x, VAL_INT, &y, VAL_INT, &range))
    return false;

  if (player < 0 || player >= MAX_PLAYERS)
  {
    Fatal("scrStructInRange: invalid player number");
    return false;
  }

  bool found = objectInRange(objectListSnapshot(apsStructLists[player]), x, y, range);

  if (!stackPushResult(VAL_BOOL, found))
    return false;

  return true;
}

bool scrPlayerPower(void)
{
  int32_t player;

  if (!stackPopParams(1, VAL_INT, &player))
    return false;
  if (player < 0 || player >= MAX_PLAYERS)
  {
    Fatal("scrPlayerPower: invalid player number");
    return false;
  }
  if (!stackPushResult(VAL_INT, asPower[player]->currentPower))
    return false;
  return true;
}

// check for a base object being in an area
static bool objectInArea(const std::vector<BASE_OBJECT*>& objList, int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
  // See if there is a droid in Area
  for (BASE_OBJECT* psCurr : objList)
  {
    // skip partially build structures
    if ((psCurr->type == OBJ_STRUCTURE) && (((STRUCTURE*)psCurr)->status != SS_BUILT))
      continue;

    int32_t ox = psCurr->x;
    int32_t oy = psCurr->y;
    if (ox >= x1 && ox <= x2 && oy >= y1 && oy <= y2)
      return true;
  }

  return false;
}

// Check for any player object being within a certain area
bool scrObjectInArea(void)
{
  int32_t player, x1, y1, x2, y2;

  if (!stackPopParams(5, VAL_INT, &player, VAL_INT, &x1, VAL_INT, &y1, VAL_INT, &x2, VAL_INT, &y2))
    return false;

  if (player < 0 || player >= MAX_PLAYERS)
  {
    Fatal("scrObjectInArea: invalid player number");
    return false;
  }

  bool found = objectInArea(objectListSnapshot(apsDroidLists[player]), x1, y1, x2, y2) ||
      objectInArea(objectListSnapshot(apsStructLists[player]), x1, y1, x2, y2);

  if (!stackPushResult(VAL_BOOL, found))
    return false;

  return true;
}

// Check for a droid being within a certain area
bool scrDroidInArea(void)
{
  int32_t player, x1, y1, x2, y2;

  if (!stackPopParams(5, VAL_INT, &player, VAL_INT, &x1, VAL_INT, &y1, VAL_INT, &x2, VAL_INT, &y2))
    return false;

  if (player < 0 || player >= MAX_PLAYERS)
  {
    Fatal("scrUnitInArea: invalid player number");
    return false;
  }

  bool found = objectInArea(objectListSnapshot(apsDroidLists[player]), x1, y1, x2, y2);

  if (!stackPushResult(VAL_BOOL, found))
    return false;

  return true;
}

// Check for a struct being within a certain Area of a position
bool scrStructInArea(void)
{
  int32_t player, x1, y1, x2, y2;

  if (!stackPopParams(5, VAL_INT, &player, VAL_INT, &x1, VAL_INT, &y1, VAL_INT, &x2, VAL_INT, &y2))
    return false;

  if (player < 0 || player >= MAX_PLAYERS)
  {
    Fatal("scrStructInArea: invalid player number");
    return false;
  }

  bool found = objectInArea(objectListSnapshot(apsStructLists[player]), x1, y1, x2, y2);

  if (!stackPushResult(VAL_BOOL, found))
    return false;

  return true;
}

bool scrSeenStructInArea(void)
{
  int32_t walls = 0, found = 0;
  int32_t player, enemy, x1, y1, x2, y2;

  // player, enemyplayer, walls, x1,r1,x2,y2
  if (!stackPopParams(7, VAL_INT, &player, VAL_INT, &enemy, VAL_BOOL, &walls, VAL_INT, &x1, VAL_INT, &y1, VAL_INT, &x2, VAL_INT, &y2))
    return false;

  if (player < 0 || player >= MAX_PLAYERS)
  {
    Fatal("scrSeenStructInArea: invalid player number");
    return false;
  }

  for (STRUCTURE* psCurr : apsStructLists[enemy])
  {
    // skip partially build structures
    if ((psCurr->type == OBJ_STRUCTURE) && (psCurr->status != SS_BUILT))
      continue;

    // possible skip walls
    if (walls && (psCurr->pStructureType->type != REF_WALL || psCurr->pStructureType->type != REF_WALLCORNER))
      continue;

    int32_t ox = psCurr->x;
    int32_t oy = psCurr->y;
    if (ox >= x1 && ox <= x2 && oy >= y1 && oy <= y2)
      // structure is in area.
      if (psCurr->visible[player])
        found = true;
  }

  if (!stackPushResult(VAL_BOOL, found))
    return false;

  return true;
}

// Check for a players structures but no walls being within a certain area
bool scrStructButNoWallsInArea(void)
{
  int32_t player, x1, y1, x2, y2;
  int32_t found = false;

  if (!stackPopParams(5, VAL_INT, &player, VAL_INT, &x1, VAL_INT, &y1, VAL_INT, &x2, VAL_INT, &y2))
    return false;

  if (player < 0 || player >= MAX_PLAYERS)
  {
    Fatal("scrStructButNoWallsInArea: invalid player number");
    return false;
  }

  for (STRUCTURE* psStruct : apsStructLists[player])
    if ((psStruct->pStructureType->type != REF_WALL) && (psStruct->pStructureType->type != REF_WALLCORNER) && (psStruct->status == SS_BUILT))
    {
      int32_t ox = psStruct->x;
      int32_t oy = psStruct->y;
      if ((ox >= x1) && (ox <= x2) && (oy >= y1) && (oy <= y2))
      {
        found = true;
        break;
      }
    }

  if (!stackPushResult(VAL_BOOL, found))
    return false;

  return true;
}

// check for the number of base objects in an area
static int32_t numObjectsInArea(const std::vector<BASE_OBJECT*>& objList, int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
  // See if there is a droid in Area
  int32_t count = 0;
  for (BASE_OBJECT* psCurr : objList)
  {
    // skip partially build structures
    if ((psCurr->type == OBJ_STRUCTURE) && (((STRUCTURE*)psCurr)->status != SS_BUILT))
      continue;

    int32_t ox = psCurr->x;
    int32_t oy = psCurr->y;
    if (ox >= x1 && ox <= x2 && oy >= y1 && oy <= y2)
      count += 1;
  }

  return count;
}

// Count the number of player objects within a certain area
bool scrNumObjectsInArea(void)
{
  int32_t player, x1, y1, x2, y2;

  if (!stackPopParams(5, VAL_INT, &player, VAL_INT, &x1, VAL_INT, &y1, VAL_INT, &x2, VAL_INT, &y2))
    return false;

  if (player < 0 || player >= MAX_PLAYERS)
  {
    Fatal("scrNumObjectsInArea: invalid player number");
    return false;
  }

  int32_t count = numObjectsInArea(objectListSnapshot(apsDroidLists[player]), x1, y1, x2, y2) + numObjectsInArea(objectListSnapshot(apsStructLists[player]), x1,
    y1, x2, y2);

  if (!stackPushResult(VAL_INT, count))
    return false;

  return true;
}

// Count the number of player droids within a certain area
bool scrNumDroidsInArea(void)
{
  int32_t player, x1, y1, x2, y2;

  if (!stackPopParams(5, VAL_INT, &player, VAL_INT, &x1, VAL_INT, &y1, VAL_INT, &x2, VAL_INT, &y2))
    return false;

  if (player < 0 || player >= MAX_PLAYERS)
  {
    Fatal("scrNumUnitInArea: invalid player number");
    return false;
  }

  int32_t count = numObjectsInArea(objectListSnapshot(apsDroidLists[player]), x1, y1, x2, y2);

  if (!stackPushResult(VAL_INT, count))
    return false;

  return true;
}

// Count the number of player structures within a certain area
bool scrNumStructsInArea(void)
{
  int32_t player, x1, y1, x2, y2;

  if (!stackPopParams(5, VAL_INT, &player, VAL_INT, &x1, VAL_INT, &y1, VAL_INT, &x2, VAL_INT, &y2))
    return false;

  if (player < 0 || player >= MAX_PLAYERS)
  {
    Fatal("scrNumStructsInArea: invalid player number");
    return false;
  }

  int32_t count = numObjectsInArea(objectListSnapshot(apsStructLists[player]), x1, y1, x2, y2);

  if (!stackPushResult(VAL_INT, count))
    return false;

  return true;
}

// Count the number of player structures but not walls within a certain area
bool scrNumStructsButNotWallsInArea(void)
{
  int32_t player, x1, y1, x2, y2;

  if (!stackPopParams(5, VAL_INT, &player, VAL_INT, &x1, VAL_INT, &y1, VAL_INT, &x2, VAL_INT, &y2))
    return false;

  if (player < 0 || player >= MAX_PLAYERS)
  {
    Fatal("scrNumStructsButNotWallsInArea: invalid player number");
    return false;
  }

  int32_t count = 0;
  for (STRUCTURE* psStruct : apsStructLists[player])
    if ((psStruct->pStructureType->type != REF_WALL) && (psStruct->pStructureType->type != REF_WALLCORNER) && (psStruct->status == SS_BUILT))
    {
      int32_t ox = psStruct->x;
      int32_t oy = psStruct->y;
      if ((ox >= x1) && (ox <= x2) && (oy >= y1) && (oy <= y2))
        count += 1;
    }

  if (!stackPushResult(VAL_INT, count))
    return false;

  return true;
}

// Count the number of structures in an area of a certain type
bool scrNumStructsByTypeInArea(void)
{
  int32_t player, type, x1, y1, x2, y2;

  if (!stackPopParams(6, VAL_INT, &player, VAL_INT, &type, VAL_INT, &x1, VAL_INT, &y1, VAL_INT, &x2, VAL_INT, &y2))
    return false;

  if (player < 0 || player >= MAX_PLAYERS)
  {
    Fatal("scrNumStructsByTypeInArea: invalid player number");
    return false;
  }

  int32_t count = 0;
  for (STRUCTURE* psStruct : apsStructLists[player])
    if ((psStruct->pStructureType->type == static_cast<uint32_t>(type)) && (psStruct->status == SS_BUILT))
    {
      int32_t ox = psStruct->x;
      int32_t oy = psStruct->y;
      if ((ox >= x1) && (ox <= x2) && (oy >= y1) && (oy <= y2))
        count += 1;
    }

  if (!stackPushResult(VAL_INT, count))
    return false;

  return true;
}

// Check for a droid having seen a certain object
bool scrDroidHasSeen(void)
{
  int32_t player;
  BASE_OBJECT* psObj;

  if (!stackPopParams(2, ST_BASEOBJECT, &psObj, VAL_INT, &player))
    return false;

  if (psObj == nullptr)
  {
    Fatal("scrUnitHasSeen: NULL object");
    return false;
  }

  if (player >= MAX_PLAYERS)
  {
    Fatal("scrUnitHasSeen:player number is too high");
    return false;
  }

  // See if any droid has seen this object
  bool seen = false;
  if (psObj->visible[player])
    seen = true;

  if (!stackPushResult(VAL_BOOL, seen))
    return false;

  return true;
}

// Check for a droid being within range of a position
bool scrDroidInRangeOfPosition(void)
{
  int32_t range, player;
  int32_t iX, iY, iZ;

  if (!stackPopParams(5, VAL_INT, &range, VAL_INT, &player, VAL_INT, &iX, VAL_INT, &iY, VAL_INT, &iZ))
    return false;

  if (player < 0 || player >= MAX_PLAYERS)
  {
    Fatal("scrUnitInRangeOfPosition: invalid player number");
    return false;
  }

  // See if there is a droid in range
  int32_t rangeSquared = range * range;
  bool found = false;
  for (DROID* psCurr : apsDroidLists[player])
  {
    int32_t dx = static_cast<int32_t>(psCurr->x) - iX;
    int32_t dy = static_cast<int32_t>(psCurr->y) - iY;
    int32_t dz = static_cast<int32_t>(psCurr->z) - iZ;

    if ((dx * dx + dy * dy + dz * dz) < rangeSquared)
    {
      found = true;
      break;
    }
  }

  if (!stackPushResult(VAL_BOOL, found))
    return false;

  return true;
}

// Enable a component to be researched
bool scrEnableComponent(void)
{
  int32_t player;
  INTERP_VAL sVal;

  if (!stackPopParams(1, VAL_INT, &player))
    return false;
  if (!stackPop(&sVal))
    return false;

  if (player >= MAX_PLAYERS)
  {
    Fatal("scrEnableComponent:player number is too high");
    return false;
  }

  // enable the appropriate component
  switch (sVal.type)
  {
    case ST_BODY:
      apCompLists[player][COMP_BODY][sVal.v.ival] = FOUND;
      break;
    case ST_PROPULSION:
      apCompLists[player][COMP_PROPULSION][sVal.v.ival] = FOUND;
      break;
    case ST_ECM:
      apCompLists[player][COMP_ECM][sVal.v.ival] = FOUND;
      break;
    case ST_SENSOR:
      apCompLists[player][COMP_SENSOR][sVal.v.ival] = FOUND;
      break;
    case ST_CONSTRUCT:
      apCompLists[player][COMP_CONSTRUCT][sVal.v.ival] = FOUND;
      break;
    case ST_WEAPON:
      apCompLists[player][COMP_WEAPON][sVal.v.ival] = FOUND;
      break;
    case ST_REPAIR:
      apCompLists[player][COMP_REPAIRUNIT][sVal.v.ival] = FOUND;
      break;
    case ST_BRAIN:
      apCompLists[player][COMP_BRAIN][sVal.v.ival] = FOUND;
      break;
    default: Fatal("scrEnableComponent: unknown type");
      return false;
  }

  return true;
}

// Make a component available
bool scrMakeComponentAvailable(void)
{
  int32_t player;
  INTERP_VAL sVal;

  if (!stackPopParams(1, VAL_INT, &player))
    return false;
  if (!stackPop(&sVal))
    return false;

  if (player >= MAX_PLAYERS)
  {
    Fatal("scrMakeComponentAvailable:player number is too high");
    return false;
  }

  // make the appropriate component available
  switch (sVal.type)
  {
    case ST_BODY:
      apCompLists[player][COMP_BODY][sVal.v.ival] = AVAILABLE;
      break;
    case ST_PROPULSION:
      apCompLists[player][COMP_PROPULSION][sVal.v.ival] = AVAILABLE;
      break;
    case ST_ECM:
      apCompLists[player][COMP_ECM][sVal.v.ival] = AVAILABLE;
      break;
    case ST_SENSOR:
      apCompLists[player][COMP_SENSOR][sVal.v.ival] = AVAILABLE;
      break;
    case ST_CONSTRUCT:
      apCompLists[player][COMP_CONSTRUCT][sVal.v.ival] = AVAILABLE;
      break;
    case ST_WEAPON:
      apCompLists[player][COMP_WEAPON][sVal.v.ival] = AVAILABLE;
      break;
    case ST_REPAIR:
      apCompLists[player][COMP_REPAIRUNIT][sVal.v.ival] = AVAILABLE;
      break;
    case ST_BRAIN:
      apCompLists[player][COMP_BRAIN][sVal.v.ival] = AVAILABLE;
      break;
    default: Fatal("scrEnableComponent: unknown type");
      return false;
  }

  return true;
}

// Add a droid
bool scrAddDroidToMissionList(void)
{
  int32_t player;
  DROID_TEMPLATE* psTemplate;
  DROID* psDroid;

  if (!stackPopParams(2, ST_TEMPLATE, &psTemplate, VAL_INT, &player))
    return false;

  /*	if ((uint8_t)player == selectedPlayer )
	{
		ASSERT( (FALSE, "scrAddDroidToMissionList: can't add own player to list") );
		return FALSE;
	}*/

  if (player >= MAX_PLAYERS)
  {
    Fatal("scrAddUnitToMissionList:player number is too high");
    return false;
  }

  
#ifdef SCRIPT_CHECK_MAX_UNITS
  // Don't build a new droid if player limit reached, unless it's a transporter.
  if (IsPlayerDroidLimitReached(player) && (psTemplate->droidType != DROID_TRANSPORTER))
  {
    DebugTrace("scrAddUnit : Max units reached for player {}\n", player);
    psDroid = nullptr;
  }
  else
#endif
    psDroid = buildMissionDroid(psTemplate, 128, 128, player);

  if (!stackPushResult(static_cast<INTERP_TYPE>(ST_DROID), (int32_t)psDroid))
    return false;

  return true;
}

// Add a droid
bool scrAddDroid(void)
{
  int32_t x, y, player;
  //	INTERP_VAL		sVal;
  DROID_TEMPLATE* psTemplate;
  DROID* psDroid;

  if (!stackPopParams(4, ST_TEMPLATE, &psTemplate, VAL_INT, &x, VAL_INT, &y, VAL_INT, &player))
    return false;
  /*	if (!stackPop(&sVal))
	{
		return FALSE;
	}
	if (sVal.type != ST_TEMPLATE)
	{
		Fatal("scrAddDroid: type mismatch for object"));
		return FALSE;
	}
	psTemplate = (DROID_TEMPLATE *)sVal.v.ival;
*/
  if (player >= MAX_PLAYERS)
  {
    Fatal("scrAddUnit:player number is too high");
    return false;
  }

  
#ifdef SCRIPT_CHECK_MAX_UNITS
  // Don't build a new droid if player limit reached, unless it's a transporter.
  if (IsPlayerDroidLimitReached(player) && (psTemplate->droidType != DROID_TRANSPORTER))
  {
    DebugTrace("scrAddUnit : Max units reached for player {}\n", player);
    psDroid = nullptr;
  }
  else
#endif
  {
    psDroid = buildDroid(psTemplate, x, y, player, false);
    if (psDroid)
    {
      addDroid(psDroid, apsDroidLists);
      if (vtolDroid(psDroid))
        // vtols start in the air
        moveMakeVtolHover(psDroid);
    }
  }

  if (!stackPushResult(static_cast<INTERP_TYPE>(ST_DROID), (int32_t)psDroid))
    return false;

  return true;
}

// Add droid to transporter

bool scrAddDroidToTransporter(void)
{
  DROID* psTransporter,* psDroid;

  if (!stackPopParams(2, ST_DROID, &psTransporter, ST_DROID, &psDroid))
    return false;

  if (psTransporter == nullptr || psDroid == nullptr)
  {
    //ignore!
    Fatal("scrAddUnitToTransporter: null unit passed");
    return true;
  }

      ASSERT_TEXT(psTransporter->droidType == DROID_TRANSPORTER, "scrAddUnitToTransporter: invalid transporter type");

  /* check for space */
  if (checkTransporterSpace(psTransporter, psDroid))
    if (droidRemove(psDroid, mission.apsDroidLists))
      grpJoin(psTransporter->psGroup, psDroid);

  return true;
}

//check for a building to have been destroyed
bool scrBuildingDestroyed(void)
{
  int32_t player;
  uint32_t structureID;

  if (!stackPopParams(2, ST_STRUCTUREID, &structureID, VAL_INT, &player))
    return false;
  /*	if (!stackPop(&sVal))
	{
		return FALSE;
	}

	if (sVal.type != ST_STRUCTUREID)
	{
		Fatal("scrBuildingDestroyed: type mismatch for object"));
		return FALSE;
	}
	structureID = (UDWORD)sVal.v.ival;
*/
  if (player >= MAX_PLAYERS)
  {
    Fatal("scrBuildingDestroyed:player number is too high");
    return false;
  }

  bool destroyed = true;
  //look thru the players list to see if the structure still exists
  for (STRUCTURE* psCurr : apsStructLists[player])
    if (psCurr->id == structureID)
      destroyed = false;

  if (!stackPushResult(VAL_BOOL, destroyed))
    return false;

  return true;
}

// Enable a structure to be built
bool scrEnableStructure(void)
{
  int32_t player, index;
  //	INTERP_VAL	sVal;

  if (!stackPopParams(2, ST_STRUCTURESTAT, &index, VAL_INT, &player))
    return false;
  /*	if (!stackPop(&sVal))
	{
		return FALSE;
	}

	if (sVal.type != ST_STRUCTURESTAT)
	{
		Fatal("scrEnableStructure: type mismatch for object"));
		return FALSE;
	}*/
  if (player >= MAX_PLAYERS)
  {
    Fatal("scrEnableStructure:player number is too high");
    return false;
  }

  if (index < 0 || index > static_cast<int32_t>(numStructureStats))
  {
    Fatal("scrEnableStructure:invalid structure stat");
    return false;
  }

  // enable the appropriate structure
  apStructTypeLists[player][index] = AVAILABLE;

  return true;
}


// Check if a structure can be built.
// currently PC skirmish only.
bool scrIsStructureAvailable(void)
{
  int32_t player, index;
  bool result;

  if (!stackPopParams(2, ST_STRUCTURESTAT, &index, VAL_INT, &player))
    return false;
  if (apStructTypeLists[player][index] == AVAILABLE)
    result = true;
  else
    result = false;

  if (!stackPushResult(VAL_BOOL, result))
    return false;
  return true;
}

//make the droid with the matching id the currently selected droid
bool scrSelectDroidByID(void)
{
  int32_t player, droidID;

  if (!stackPopParams(2, ST_DROIDID, &droidID, VAL_INT, &player))
    return false;
  /*	if (!stackPop(&sVal))
	{
		return FALSE;
	}

	if (sVal.type != ST_DROIDID)
	{
		Fatal("scrSelectDroidByID: type mismatch for object"));
		return FALSE;
	}
*/
  if (player >= MAX_PLAYERS)
  {
    Fatal("scrSelectUnitByID:player number is too high");
    return false;
  }

  bool selected = false;
  if (selectDroidByID(droidID, player))
    selected = true;

  //store the reult cos might need to check the droid exists before doing anything else
  if (!stackPushResult(VAL_BOOL, selected))
    return false;
  return true;
}

// Pop up a message box with a number value in it
bool scrNumMB(void)
{
  int32_t val;

  if (!stackPopParams(1, VAL_INT, &val))
    return false;

  /*	gameTimeStop();
	DBERROR(("scrNumMB: called by script with value: %d", val));
	gameTimeStart();*/
  DebugTrace("scrNumMB: called by script with value: {}\n", val);

  return true;
}

// Do an approximation to a square root
bool scrApproxRoot(void)
{
  int32_t val1, val2;

  if (!stackPopParams(2, VAL_INT, &val1, VAL_INT, &val2))
    return false;

  if (val1 < val2)
    val1 = val2 + (val1 >> 1);
  else
    val1 = val1 + (val2 >> 1);

  if (!stackPushResult(VAL_INT, val1))
    return false;
  return true;
}

extern void intShowReticuleButton(uint32_t id, bool Show);
// Add a reticule button to the interface
bool scrAddReticuleButton(void)
{
  int32_t val;

  if (!stackPopParams(1, VAL_INT, &val))
    return false;


  //set the appropriate flag to 'draw' the button
  switch (val)
  {
    case IDRET_OPTIONS:
      // bit of a hack here to keep compatibility with old scripts
      widgReveal(psWScreen, IDRET_COMMAND);
      break;
    case IDRET_COMMAND:
      widgReveal(psWScreen, IDRET_COMMAND);
      break;
    case IDRET_BUILD:
      widgReveal(psWScreen, IDRET_BUILD);
      break;
    case IDRET_MANUFACTURE:
      widgReveal(psWScreen, IDRET_MANUFACTURE);
      break;
    case IDRET_RESEARCH:
      widgReveal(psWScreen, IDRET_RESEARCH);
      break;
    case IDRET_INTEL_MAP:
      widgReveal(psWScreen, IDRET_INTEL_MAP);
      break;
    case IDRET_DESIGN:
      widgReveal(psWScreen, IDRET_DESIGN);
      break;
    case IDRET_CANCEL:
      widgReveal(psWScreen, IDRET_CANCEL);
      break;
    default: Fatal("scrAddReticuleButton: Invalid reticule Button ID");
      return false;
  }
  return true;
}

//Remove a reticule button from the interface
bool scrRemoveReticuleButton(void)
{
  int32_t val;
  int32_t bReset;

  if (!stackPopParams(2, VAL_INT, &val, VAL_BOOL, &bReset))
    return false;

  if (bInTutorial)
    if (bReset)	// not always desirable
      intResetScreen(true);
  switch (val)
  {
    case IDRET_OPTIONS:
      // bit of a hack here to keep compatibility with old scripts
      widgHide(psWScreen, IDRET_COMMAND);
      break;
    case IDRET_COMMAND:
      widgHide(psWScreen, IDRET_COMMAND);
      break;
    case IDRET_BUILD:
      widgHide(psWScreen, IDRET_BUILD);
      break;
    case IDRET_MANUFACTURE:
      widgHide(psWScreen, IDRET_MANUFACTURE);
      break;
    case IDRET_RESEARCH:
      widgHide(psWScreen, IDRET_RESEARCH);
      break;
    case IDRET_INTEL_MAP:
      widgHide(psWScreen, IDRET_INTEL_MAP);
      break;
    case IDRET_DESIGN:
      widgHide(psWScreen, IDRET_DESIGN);
      break;
    case IDRET_CANCEL:
      widgHide(psWScreen, IDRET_CANCEL);
      break;
    default: Fatal("scrAddReticuleButton: Invalid reticule Button ID");
      return false;
  }
  return true;
}

// add a message to the Intelligence Display
bool scrAddMessage(void)
{
  int32_t msgType, player;
  int32_t playImmediate;
  VIEWDATA* psViewData;

  if (!stackPopParams(4, ST_INTMESSAGE, &psViewData, VAL_INT, &msgType, VAL_INT, &player, VAL_BOOL, &playImmediate))
    return false;

  if (player >= MAX_PLAYERS)
  {
    Fatal("scrAddMessage:player number is too high");
  }

  //create the message
  MESSAGE* psMessage = addMessage(msgType, false, player);
  if (psMessage)
  {
    //set the data
    psMessage->pViewData = (MSG_VIEWDATA*)psViewData;
    if (msgType == MSG_PROXIMITY && psMessage->pViewData)
    {
      //check the z value is at least the height of the terrain
      uint32_t height = map_Height(static_cast<VIEW_PROXIMITY*>(psViewData->pData)->x, static_cast<VIEW_PROXIMITY*>(psViewData->pData)->y);
      if (static_cast<VIEW_PROXIMITY*>(psViewData->pData)->z < height)
        static_cast<VIEW_PROXIMITY*>(psViewData->pData)->z = height;
    }

    if (playImmediate)
    {
      displayImmediateMessage(psMessage);
      stopReticuleButtonFlash(IDRET_INTEL_MAP);
    }
  }

  return true;
}

// remove a message from the Intelligence Display
bool scrRemoveMessage(void)
{
  int32_t msgType, player;
  VIEWDATA* psViewData;

  if (!stackPopParams(3, ST_INTMESSAGE, &psViewData, VAL_INT, &msgType, VAL_INT, &player))
    return false;

  if (player >= MAX_PLAYERS)
  {
    Fatal("scrAddMessage:player number is too high");
  }

  //find the message
  MESSAGE* psMessage = findMessage((MSG_VIEWDATA*)psViewData, static_cast<MESSAGE_TYPE>(msgType), player);
  if (psMessage)
  //delete it
    removeMessage(psMessage, player);
  else
  {
    Fatal("scrRemoveMessage:cannot find message - %s", psViewData->pName);
  }

  return true;
}

/*builds a droid in the specified factory*/
bool scrBuildDroid(void)
{
  int32_t player, productionRun;
  //	INTERP_VAL		sVal, sVal2;
  STRUCTURE* psFactory;
  DROID_TEMPLATE* psTemplate;

  if (!stackPopParams(4, ST_TEMPLATE, &psTemplate, ST_STRUCTURE, &psFactory, VAL_INT, &player, VAL_INT, &productionRun))
    return false;

  if (psFactory == nullptr)
  {
    Fatal("scrBuildUnit: NULL factory object");
    return false;
  }

  if (player >= MAX_PLAYERS)
  {
    Fatal("scrBuildUnit:player number is too high");
    return false;
  }

  if (productionRun > UINT8_MAX)
  {
    Fatal("scrBuildUnit: production run too high");
    return false;
  }

    ASSERT_TEXT((psFactory->pStructureType->type == REF_FACTORY || psFactory->pStructureType->type == REF_CYBORG_FACTORY || psFactory->pStructureType->type
           == REF_VTOL_FACTORY), "scrBuildUnit: structure is not a factory");
  
  //check building the right sort of droid for the factory
  if (!validTemplateForFactory(psTemplate, psFactory))
  {
    Fatal("scrBuildUnit: invalid template - %s for factory - %s", psTemplate->aName, psFactory->pStructureType->pName);
  }

  structSetManufacture(psFactory, psTemplate, productionRun);

  return true;
}

// for a specified structure, set the assembly point droids go to when built
bool scrSetAssemblyPoint(void)
{
  int32_t x, y;
  STRUCTURE* psBuilding;

  if (!stackPopParams(3, ST_STRUCTURE, &psBuilding, VAL_INT, &x, VAL_INT, &y))
    return false;

  if (psBuilding == nullptr)
  {
    Fatal("scrSetAssemblyPoint: NULL structure");
    return false;
  }

  if (psBuilding->pStructureType->type != REF_FACTORY && psBuilding->pStructureType->type != REF_CYBORG_FACTORY && psBuilding->pStructureType->type
    != REF_VTOL_FACTORY)
  {
    Fatal("scrSetAssemblyPoint: structure is not a factory");
    return false;
  }

  setAssemblyPoint(((FACTORY*)psBuilding->pFunctionality)->psAssemblyPoint, x, y, psBuilding->player, true);

  return true;
}

// test for structure is idle or not
bool scrStructureIdle(void)
{
  //	INTERP_VAL	sVal;
  STRUCTURE* psBuilding;

  if (!stackPopParams(1, ST_STRUCTURE, &psBuilding))
    return false;
  //	DBPRINTF(("scrStructureIdle called\n"));

  if (psBuilding == nullptr)
  {
    Fatal("scrStructureIdle: NULL structure");
    return false;
  }

  //test for idle
  bool idle = false;
  if (structureIdle(psBuilding))
    idle = true;

  //	DBPRINTF(("structure %p is %d\n",psBuilding,idle));

  if (!stackPushResult(VAL_BOOL, idle))
    return false;

  return true;
}

// sends a players droids to a location to attack
bool scrAttackLocation(void)
{
  int32_t player, x, y;

  if (!stackPopParams(3, VAL_INT, &x, VAL_INT, &y, VAL_INT, &player))
    return false;

  if (player >= MAX_PLAYERS)
  {
    Fatal("scrAttackLocation:player number is too high");
    return false;
  }

  attackLocation(x, y, player);

  return true;
}

//Destroy a feature
bool scrDestroyFeature(void)
{
  FEATURE* psFeature;
  //	INTERP_VAL	sVal;

  if (!stackPopParams(1, ST_FEATURE, &psFeature))
    return false;

  if (psFeature == nullptr)
    
  removeFeature(psFeature);

  return true;
}

// static vars to enum features.
static FEATURE_STATS* psFeatureStatToFind[MAX_PLAYERS];
static int32_t playerToEnum[MAX_PLAYERS];
static int32_t getFeatureCount[MAX_PLAYERS] = {0};
//static	FEATURE			*psCurrEnumFeature[MAX_PLAYERS];

// init enum visible features.
bool scrInitGetFeature(void)
{
  int32_t player, iFeat, bucket;

  if (!stackPopParams(3, ST_FEATURESTAT, &iFeat, VAL_INT, &player, VAL_INT, &bucket))
    return false;

  psFeatureStatToFind[bucket] = asFeatureStats + iFeat;				// find this stat
  playerToEnum[bucket] = player;				// that this player can see
  //	psCurrEnumFeature[bucket]		= apsFeatureLists[0];			
  getFeatureCount[bucket] = 0;					// start at the beginning of list.
  return true;
}

// get next visible feature of required type
// notes:	can't rely on just using the feature list, since it may change 
//			between calls, Use an index into list instead.
//			Doesn't return Features sharing a tile with a structure.
//			Skirmish Only, dunno if kev uses this?
bool scrGetFeature(void)
{
  int32_t bucket;
  FEATURE* psFeat;

  if (!stackPopParams(1, VAL_INT, &bucket))
    return false;

  std::vector<FEATURE*> featSnapshot(apsFeatureLists[0].begin(), apsFeatureLists[0].end());
  int32_t count = 0;
  // go to the correct start point in the feature list.
  while (count < getFeatureCount[bucket] && count < static_cast<int32_t>(featSnapshot.size()))
    count++;

  if (count >= static_cast<int32_t>(featSnapshot.size()))		// no more to find.
  {
    if (!stackPushResult(static_cast<INTERP_TYPE>(ST_FEATURE), NULL))
      return false;
    return true;
  }
  psFeat = featSnapshot[count];

  // check to see if badly called
  if (psFeatureStatToFind[bucket] == nullptr)
  {
    DebugTrace("invalid feature to find. possibly due to save game\n");
    if (!stackPushResult(static_cast<INTERP_TYPE>(ST_FEATURE), NULL))
      return false;
    return true;
  }

  // begin searching the feature list for the required stat.
  while (count < static_cast<int32_t>(featSnapshot.size()))
  {
    psFeat = featSnapshot[count];
    if ((psFeat->psStats->subType == psFeatureStatToFind[bucket]->subType) && (psFeat->visible[playerToEnum[bucket]] != 0) && !
      TILE_HAS_STRUCTURE(mapTile(psFeat->x>>TILE_SHIFT,psFeat->y>>TILE_SHIFT)) && !fireOnLocation(psFeat->x, psFeat->y)		// not burning.
    )
    {
      if (!stackPushResult(static_cast<INTERP_TYPE>(ST_FEATURE), (int32_t)psFeat))	//	push result
        return false;

      getFeatureCount[bucket]++;
      return true;
    }
    getFeatureCount[bucket]++;
    count++;
  }

  // none found
  if (!stackPushResult(static_cast<INTERP_TYPE>(ST_FEATURE), static_cast<uint32_t>(NULL)))
    return false;
  return true;
}

/*

// enum next visible feature of required type.
// note: wont return features covered by structures (ie oil resources)
// YUK NASTY BUG. CANT RELY ON THE FEATURE LIST BETWEEN CALLS.
BOOL scrGetFeature(void)
{
	SDWORD	bucket;
		
	if ( !stackPopParams(1,VAL_INT,&bucket) )
	{
		return FALSE;
	}

	while(psCurrEnumFeature[bucket])
	{
		if(	( psCurrEnumFeature[bucket]->psStats->subType == psFeatureStatToFind[bucket]->subType)
			&&
			( psCurrEnumFeature[bucket]->visible[playerToEnum[bucket]]	!= 0)
			&& 
			!TILE_HAS_STRUCTURE(mapTile(psCurrEnumFeature[bucket]->x>>TILE_SHIFT,psCurrEnumFeature[bucket]->y>>TILE_SHIFT) )
		   )
		{
			if (!stackPushResult(ST_FEATURE,(UDWORD) psCurrEnumFeature[bucket]))			//	push result
			{
				return FALSE;
			}
			psCurrEnumFeature[bucket] = psCurrEnumFeature[bucket]->psNext;				
			return TRUE;
		}

		psCurrEnumFeature[bucket] = psCurrEnumFeature[bucket]->psNext;
	}
	// push NULL, none found;
	if (!stackPushResult(ST_FEATURE, (UDWORD)NULL))
	{
		return FALSE;
	}
	return TRUE;
}
*/

//Add a feature
bool scrAddFeature(void)
{
  FEATURE* psFeat = nullptr;
  int32_t iX, iY, iFeat;

  if (!stackPopParams(3, ST_FEATURESTAT, &iFeat, VAL_INT, &iX, VAL_INT, &iY))
    return false;

  FEATURE_STATS* psStat = asFeatureStats + iFeat;

  
  if (psStat != nullptr)
  {
    int32_t iMapX = iX >> TILE_SHIFT;
    int32_t iMapY = iY >> TILE_SHIFT;

    /* check for wrecked feature already on-tile and remove */
    std::vector<FEATURE*> featCheck(apsFeatureLists[0].begin(), apsFeatureLists[0].end());
    for (FEATURE* psFeatCheck : featCheck)
    {
      psFeat = psFeatCheck;
      int32_t iTestX = psFeat->x >> TILE_SHIFT;
      int32_t iTestY = psFeat->y >> TILE_SHIFT;

      if ((iTestX == iMapX) && (iTestY == iMapY))
      {
        if (psFeat->psStats->subType == FEAT_BUILD_WRECK)
        {
          /* remove feature */
          removeFeature(psFeat);
          break;
        }
        Fatal("scrAddFeature: building feature on tile already occupied\n");
      }
    }

    psFeat = buildFeature(psStat, iX, iY, false);
  }

  if (!stackPushResult(static_cast<INTERP_TYPE>(ST_FEATURE), (uint32_t)psFeat))
    return false;

  return true;
}

//Add a structure
bool scrAddStructure(void)
{
  STRUCTURE* psStruct = nullptr;
  int32_t iX, iY;//, iWidth, iBreadth;
  int32_t iStruct, iPlayer;//, iW, iB;

  if (!stackPopParams(4, ST_STRUCTURESTAT, &iStruct, VAL_INT, &iPlayer, VAL_INT, &iX, VAL_INT, &iY))
    return false;

  STRUCTURE_STATS* psStat = asStructureStats + iStruct;

  
  if (psStat != nullptr)
  {
    /* offset coords so building centre at (iX, iY) */
    /*		no longer necessary - buildStruct no longer uses top left
        iX -= psStat->baseWidth*TILE_UNITS/2;
        iY -= psStat->baseBreadth*TILE_UNITS/2;*/

    int32_t iMapX = iX >> TILE_SHIFT;
    int32_t iMapY = iY >> TILE_SHIFT;

    /* check for structure already on-tile */
    if (TILE_HAS_STRUCTURE(mapTile(iMapX,iMapY)))
      Fatal("scrAddStructure: tile already occupied by structure\n");

    psStruct = buildStructure(psStat, iX, iY, iPlayer, false);
    if (psStruct != nullptr)
    {
      psStruct->status = SS_BUILT;
      buildingComplete(psStruct);

      /*
      Apart from this being wrong (iWidth = 0 when psStat->baseWidth = 1 
      and you end up in an infinite loop) we don't need to do this here 
      since the map is flattened as part of buildStructure 

iWidth   = psStat->baseWidth/2;
iBreadth = psStat->baseBreadth/2;

// flatten tiles across building base
for ( iW=iMapX; iW<=iMapX+(SDWORD)psStat->baseWidth; iW+=iWidth )
{
  for ( iB=iMapY; iB<=iMapY+(SDWORD)psStat->baseBreadth; iB+=iBreadth )
  {
    setTileHeight(iW, iB, psStruct->z);
  }
}*/
    }
  }

  if (!stackPushResult(static_cast<INTERP_TYPE>(ST_STRUCTURE), (uint32_t)psStruct))
    return false;

  return true;
}

//Destroy a structure
bool scrDestroyStructure(void)
{
  STRUCTURE* psStruct;

  if (!stackPopParams(1, ST_STRUCTURE, &psStruct))
    return false;

  if (psStruct == nullptr)
    
  removeStruct(psStruct, true);

  return true;
}

//NEXT 2 FUNCS ONLY USED IN MULTIPLAYER AS FAR AS I KNOW (25 AUG98) alexl.
// static vars to enum structs;
static STRUCTURE_STATS* psStructStatToFind;
static uint32_t playerToEnumStruct;
static uint32_t enumStructCount;
static bool structfindany;

// init enum visible structures.
bool scrInitEnumStruct(void)
{
  int32_t player, iStat, targetplayer, any;

  if (!stackPopParams(4, VAL_BOOL, &any, ST_STRUCTURESTAT, &iStat, VAL_INT, &player, VAL_INT, &targetplayer))
    return false;

  if (any == 1)
    structfindany = true;
  else
    structfindany = false;
  psStructStatToFind = asStructureStats + iStat;
  playerToEnumStruct = static_cast<uint32_t>(player);
  enumStructCount = 0;
  return true;
}

bool scrEnumStruct(void)
{
  STRUCTURE* psStruct;

  std::vector<STRUCTURE*> structSnapshot(apsStructLists[playerToEnumStruct].begin(), apsStructLists[playerToEnumStruct].end());
  // go to the correct start point in the structure list.
  uint32_t count = 0;
  while (count < enumStructCount && count < structSnapshot.size())
    count++;

  if (count >= structSnapshot.size())		// no more to find.
  {
    if (!stackPushResult(static_cast<INTERP_TYPE>(ST_STRUCTURE), NULL))
      return false;
    return true;
  }
  psStruct = structSnapshot[count];

  while (count < structSnapshot.size())	// find a visible structure of required type.
  {
    psStruct = structSnapshot[count];
    //		if(	(structfindany || (psStruct->pStructureType->type == psStructStatToFind->type))
    if ((structfindany || (psStruct->pStructureType->ref == psStructStatToFind->ref)) && (psStruct->visible[playerToEnumStruct]))
    {
      if (!stackPushResult(static_cast<INTERP_TYPE>(ST_STRUCTURE), (uint32_t)psStruct))			//	push result
        return false;
      enumStructCount++;
      return true;
    }
    enumStructCount++;
    count++;
  }
  // push NULL, none found;
  if (!stackPushResult(static_cast<INTERP_TYPE>(ST_STRUCTURE), static_cast<uint32_t>(NULL)))
    return false;
  return true;
}

/*looks to see if a structure (specified by type) exists and is being built*/
bool scrStructureBeingBuilt(void)
{
  //	INTERP_VAL			sVal;
  uint32_t structInc;
  int32_t player;

  if (!stackPopParams(2, ST_STRUCTURESTAT, &structInc, VAL_INT, &player))
    return false;

  /*	if (!stackPop(&sVal))
    {
      return FALSE;
    }
  
    if (sVal.type != ST_STRUCTURESTAT)
    {
      Fatal("scrStructureBeingBuilt: type mismatch for object"));
      return FALSE;
    }
    psStats = (STRUCTURE_STATS *)(asStructureStats + sVal.v.ival);
  */
  if (player >= MAX_PLAYERS)
  {
    Fatal("scrStructureBeingBuilt:player number is too high");
    return false;
  }

  STRUCTURE_STATS* psStats = asStructureStats + structInc;
  bool beingBuilt = false;
  if (checkStructureStatus(psStats, player, SS_BEING_BUILT))
    beingBuilt = true;

  if (!stackPushResult(VAL_BOOL, beingBuilt))
    return false;

  return true;
}


// multiplayer skirmish only for now.
// returns TRUE if a specific struct is complete. I know it's like the previous func, 
bool scrStructureComplete(void)
{
  STRUCTURE* psStruct;
  bool result;
  if (!stackPopParams(1, ST_STRUCTURE, &psStruct))
    return false;
  if (psStruct->status == SS_BUILT)
    result = true;
  else
    result = false;
  if (!stackPushResult(VAL_BOOL, result))
    return false;

  return true;
}


/*looks to see if a structure (specified by type) exists and built*/
bool scrStructureBuilt(void)
{
  //	INTERP_VAL			sVal;
  uint32_t structInc;
  int32_t player;

  if (!stackPopParams(2, ST_STRUCTURESTAT, &structInc, VAL_INT, &player))
    return false;

  /*	if (!stackPop(&sVal))
    {
      return FALSE;
    }
  
    if (sVal.type != ST_STRUCTURESTAT)
    {
      Fatal("scrStructureBuilt: type mismatch for object"));
      return FALSE;
    }
    psStats = (STRUCTURE_STATS *)(asStructureStats + sVal.v.ival);
  */
  if (player >= MAX_PLAYERS)
  {
    Fatal("scrStructureBuilt:player number is too high");
    return false;
  }

  STRUCTURE_STATS* psStats = asStructureStats + structInc;

  bool built = false;
  if (checkStructureStatus(psStats, player, SS_BUILT))
    built = true;
  if (!stackPushResult(VAL_BOOL, built))
    return false;
  return true;
}

/*centre the view on an object - can be droid/structure or feature */
bool scrCentreView(void)
{
  BASE_OBJECT* psObj;
  //	INTERP_VAL	sVal;

  if (!stackPopParams(1, ST_BASEOBJECT, &psObj))
    return false;

  if (psObj == nullptr)
  {
    Fatal("scrCentreView: NULL object");
    return false;
  }

  //centre the view on the objects x/y
  setViewPos(psObj->x >> TILE_SHIFT, psObj->y >> TILE_SHIFT,false);

  return true;
}

/*centre the view on a position */
bool scrCentreViewPos(void)
{
  int32_t x, y;

  if (!stackPopParams(2, VAL_INT, &x, VAL_INT, &y))
    return false;

  if ((x < 0) || (x >= static_cast<int32_t>(mapWidth) * TILE_UNITS) || (y < 0) || (y >= static_cast<int32_t>(mapHeight) * TILE_UNITS))
  {
    Fatal("scrCenterViewPos: coords off map");
    return false;
  }

  //centre the view on the objects x/y
  setViewPos(x >> TILE_SHIFT, y >> TILE_SHIFT,false);

  return true;
}

// Get a pointer to a structure based on a stat - returns NULL if cannot find one
bool scrGetStructure(void)
{
  int32_t player, index;
  STRUCTURE* psStruct;

  if (!stackPopParams(2, ST_STRUCTURESTAT, &index, VAL_INT, &player))
    return false;

  if (player >= MAX_PLAYERS)
  {
    Fatal("scrGetStructure:player number is too high");
    return false;
  }

  uint32_t structType = asStructureStats[index].ref;

  //search the players' list of built structures to see if one exists
  bool found = false;
  psStruct = nullptr;
  for (STRUCTURE* psCheck : apsStructLists[player])
    if (psCheck->pStructureType->ref == structType)
    {
      psStruct = psCheck;
      found = true;
      break;
    }

  //make sure pass NULL back if not got one
  if (!found)
    psStruct = nullptr;

  if (!stackPushResult(static_cast<INTERP_TYPE>(ST_STRUCTURE), (uint32_t)psStruct))
    return false;

  return true;
}

// Get a pointer to a template based on a component stat - returns NULL if cannot find one
bool scrGetTemplate(void)
{
  int32_t player;
  DROID_TEMPLATE* psTemplate;
  INTERP_VAL sVal;
  uint32_t i;

  if (!stackPopParams(1, VAL_INT, &player))
    return false;

  if (player >= MAX_PLAYERS)
  {
    Fatal("scrGetTemplate:player number is too high");
    return false;
  }

  if (!stackPop(&sVal))
    return false;

  //search the players' list of templates to see if one exists
  bool found = false;
  for (psTemplate = apsDroidTemplates[player]; psTemplate != nullptr; psTemplate = psTemplate->psNext)
  {
    switch (sVal.type)
    {
      case ST_BODY:
        if (psTemplate->asParts[COMP_BODY] == sVal.v.ival)
          found = true;
        break;
      case ST_PROPULSION:
        if (psTemplate->asParts[COMP_PROPULSION] == sVal.v.ival)
          found = true;
        break;
      case ST_ECM:
        if (psTemplate->asParts[COMP_ECM] == sVal.v.ival)
          found = true;
        break;
      case ST_SENSOR:
        if (psTemplate->asParts[COMP_SENSOR] == sVal.v.ival)
          found = true;
        break;
      case ST_CONSTRUCT:
        if (psTemplate->asParts[COMP_CONSTRUCT] == sVal.v.ival)
          found = true;
        break;
      case ST_REPAIR:
        if (psTemplate->asParts[COMP_REPAIRUNIT] == sVal.v.ival)
          found = true;
        break;
      case ST_WEAPON:
        for (i = 0; i < DROID_MAXWEAPS; i++)
          if (psTemplate->asWeaps[i] == static_cast<uint32_t>(sVal.v.ival))
          {
            found = true;
            break;
          }
        break;
      default: Fatal("scrGetTemplate: unknown type");
        return false;
    }

    if (found)
      break;
  }

  //make sure pass NULL back if not got one
  if (!found)
    psTemplate = nullptr;

  if (!stackPushResult(static_cast<INTERP_TYPE>(ST_TEMPLATE), (uint32_t)psTemplate))
    return false;

  return true;
}

// Get a pointer to a droid based on a component stat - returns NULL if cannot find one
bool scrGetDroid(void)
{
  int32_t player;
  DROID* psDroid;
  INTERP_VAL sVal;
  uint32_t i;

  if (!stackPopParams(1, VAL_INT, &player))
    return false;

  if (player >= MAX_PLAYERS)
  {
    Fatal("scrGetUnit:player number is too high");
    return false;
  }

  if (!stackPop(&sVal))
    return false;

  //search the players' list of droid to see if one exists
  bool found = false;
  psDroid = nullptr;
  for (DROID* psCheck : apsDroidLists[player])
  {
    psDroid = psCheck;
    switch (sVal.type)
    {
      case ST_BODY:
        if (psDroid->asBits[COMP_BODY].nStat == static_cast<uint32_t>(sVal.v.ival))
          found = true;
        break;
      case ST_PROPULSION:
        if (psDroid->asBits[COMP_PROPULSION].nStat == static_cast<uint32_t>(sVal.v.ival))
          found = true;
        break;
      case ST_ECM:
        if (psDroid->asBits[COMP_ECM].nStat == static_cast<uint32_t>(sVal.v.ival))
          found = true;
        break;
      case ST_SENSOR:
        if (psDroid->asBits[COMP_SENSOR].nStat == static_cast<uint32_t>(sVal.v.ival))
          found = true;
        break;
      case ST_CONSTRUCT:
        if (psDroid->asBits[COMP_CONSTRUCT].nStat == static_cast<uint32_t>(sVal.v.ival))
          found = true;
        break;
      case ST_REPAIR:
        if (psDroid->asBits[COMP_REPAIRUNIT].nStat == static_cast<uint32_t>(sVal.v.ival))
          found = true;
        break;
      case ST_WEAPON:
        for (i = 0; i < DROID_MAXWEAPS; i++)
          if (psDroid->asWeaps[i].nStat == static_cast<uint32_t>(sVal.v.ival))
          {
            found = true;
            break;
          }
        break;
      default: Fatal("scrGetUnit: unknown type");
        return false;
    }

    if (found)
      break;
  }

  //make sure pass NULL back if not got one
  if (!found)
    psDroid = nullptr;

  if (!stackPushResult(static_cast<INTERP_TYPE>(ST_DROID), (uint32_t)psDroid))
    return false;

  return true;
}

// Sets all the scroll params for the map
bool scrSetScrollParams(void)
{
  int32_t minX, minY, maxX, maxY;

  if (!stackPopParams(4, VAL_INT, &minX, VAL_INT, &minY, VAL_INT, &maxX, VAL_INT, &maxY))
    return false;

  //check the values entered are valid
  if (minX < 0)
  {
    Fatal("Minimum scroll x value is less than zero - ", minX);
    return false;
  }
  if (minY < 0)
    Fatal("Minimum scroll y value is less than zero - ", minY);
  if (maxX > static_cast<int32_t>(mapWidth))
    Fatal("Maximum scroll x value is greater than mapWidth - ", maxX);
  if (maxX < static_cast<int32_t>(visibleXTiles + 1))
    Fatal("Maximum scroll x has to be bigger than Visible Width(22) - ", maxX);
  if (maxY > static_cast<int32_t>(mapHeight))
    Fatal("Maximum scroll y value is greater than mapWidth - ", maxY);
  if (maxY < static_cast<int32_t>(visibleYTiles + 1))
    Fatal("Maximum scroll y has to be bigger than Visible Height(22) - ", maxY);

  int32_t prevMinX = scrollMinX;
  int32_t prevMinY = scrollMinY;
  int32_t prevMaxX = scrollMaxX;
  int32_t prevMaxY = scrollMaxY;

  scrollMinX = minX;
  scrollMaxX = maxX;
  scrollMinY = minY;
  scrollMaxY = maxY;

  //when the scroll limits change midgame - need to redo the lighting
  //initLighting(scrollMinX, scrollMinY, scrollMaxX, scrollMaxY);
  initLighting(prevMinX < scrollMinX ? prevMinX : scrollMinX, prevMinY < scrollMinY ? prevMinY : scrollMinY,
               prevMaxX < scrollMaxX ? prevMaxX : scrollMaxX, prevMaxY < scrollMaxY ? prevMaxY : scrollMaxY);

  return true;
}

// Sets the scroll minX separately for the map
bool scrSetScrollMinX(void)
{
  int32_t minX;

  if (!stackPopParams(1, VAL_INT, &minX))
    return false;

  //check the value entered are valid
  if (minX < 0)
  {
    Fatal("Minimum scroll x value is less than zero - ", minX);
    return false;
  }

  int32_t prevMinX = scrollMinX;

  scrollMinX = minX;

  //when the scroll limits change midgame - need to redo the lighting
  //initLighting(scrollMinX, scrollMinY, scrollMaxX, scrollMaxY);
  initLighting(prevMinX < scrollMinX ? prevMinX : scrollMinX, scrollMinY, scrollMaxX, scrollMaxY);

  return true;
}

// Sets the scroll minY separately for the map
bool scrSetScrollMinY(void)
{
  int32_t minY;

  if (!stackPopParams(1, VAL_INT, &minY))
    return false;

  //check the value entered are valid
  if (minY < 0)
  {
    Fatal("Minimum scroll y value is less than zero - ", minY);
    return false;
  }

  int32_t prevMinY = scrollMinY;

  scrollMinY = minY;

  //when the scroll limits change midgame - need to redo the lighting
  //initLighting(scrollMinX, scrollMinY, scrollMaxX, scrollMaxY);
  initLighting(scrollMinX, prevMinY < scrollMinY ? prevMinY : scrollMinY, scrollMaxX, scrollMaxY);

  return true;
}

// Sets the scroll maxX separately for the map
bool scrSetScrollMaxX(void)
{
  int32_t maxX;

  if (!stackPopParams(1, VAL_INT, &maxX))
    return false;

  //check the value entered are valid
  if (maxX > static_cast<int32_t>(mapWidth))
  {
    Fatal("Maximum scroll x value is greater than mapWidth - ", maxX);
    return false;
  }

  int32_t prevMaxX = scrollMaxX;

  scrollMaxX = maxX;

  //when the scroll limits change midgame - need to redo the lighting
  //initLighting(scrollMinX, scrollMinY, scrollMaxX, scrollMaxY);
  initLighting(scrollMinX, scrollMinY, prevMaxX < scrollMaxX ? prevMaxX : scrollMaxX, scrollMaxY);

  return true;
}

// Sets the scroll maxY separately for the map
bool scrSetScrollMaxY(void)
{
  int32_t maxY;

  if (!stackPopParams(1, VAL_INT, &maxY))
    return false;

  //check the value entered are valid
  if (maxY > static_cast<int32_t>(mapHeight))
  {
    Fatal("Maximum scroll y value is greater than mapWidth - ", maxY);
    return false;
  }

  int32_t prevMaxY = scrollMaxY;

  scrollMaxY = maxY;

  //when the scroll limits change midgame - need to redo the lighting
  //initLighting(scrollMinX, scrollMinY, scrollMaxX, scrollMaxY);
  initLighting(scrollMinX, scrollMinY, scrollMaxX, prevMaxY < scrollMaxY ? prevMaxY : scrollMaxY);

  return true;
}

// Sets which sensor will be used as the default for a player
bool scrSetDefaultSensor(void)
{
  int32_t player;
  uint32_t sensorInc;

  if (!stackPopParams(2, ST_SENSOR, &sensorInc, VAL_INT, &player))
    return false;

  if (player >= MAX_PLAYERS)
  {
    Fatal("scrSetDefaultSensor:player number is too high");
    return false;
  }

  //check is a valid sensor Inc
  if (sensorInc > numSensorStats)
  {
    Fatal("scrSetDefaultSensor: Sensor Inc is too high - %d", sensorInc);
    return false;
  }

  //check that this sensor is a default sensor
  if (asSensorStats[sensorInc].location != LOC_DEFAULT)
  {
    Fatal("scrSetDefaultSensor: This sensor is not a default one - %s", getStatName(&asSensorStats[sensorInc]) );
    return false;
  }

  //assign since OK!
  aDefaultSensor[player] = sensorInc;

  return true;
}

// Sets which ECM will be used as the default for a player
bool scrSetDefaultECM(void)
{
  int32_t player;
  uint32_t ecmInc;

  if (!stackPopParams(2, ST_ECM, &ecmInc, VAL_INT, &player))
    return false;

  if (player >= MAX_PLAYERS)
  {
    Fatal("scrSetDefaultECM:player number is too high");
    return false;
  }

  //check is a valid ecmInc
  if (ecmInc > numECMStats)
  {
    Fatal("scrSetDefaultECM: ECM Inc is too high - %d", ecmInc);
    return false;
  }

  //check that this ecm is a default ecm
  if (asECMStats[ecmInc].location != LOC_DEFAULT)
  {
    Fatal("scrSetDefaultECM: This ecm is not a default one - %s", getStatName(&asECMStats[ecmInc]));
    return false;
  }

  //assign since OK!
  aDefaultECM[player] = ecmInc;

  return true;
}

// Sets which RepairUnit will be used as the default for a player
bool scrSetDefaultRepair(void)
{
  int32_t player;
  uint32_t repairInc;

  if (!stackPopParams(2, ST_REPAIR, &repairInc, VAL_INT, &player))
    return false;

  if (player >= MAX_PLAYERS)
  {
    Fatal("scrSetDefaultRepair:player number is too high");
    return false;
  }

  //check is a valid repairInc
  if (repairInc > numRepairStats)
  {
    Fatal("scrSetDefaultRepair: Repair Inc is too high - %d", repairInc);
    return false;
  }

  //check that this repair is a default repair
  if (asRepairStats[repairInc].location != LOC_DEFAULT)
  {
    Fatal("scrSetDefaultRepair: This repair is not a default one - %s", getStatName(&asRepairStats[repairInc]));
    return false;
  }

  //assign since OK!
  aDefaultRepair[player] = repairInc;

  return true;
}

// Sets the structure limits for a player
bool scrSetStructureLimits(void)
{
  int32_t player, limit;
  uint32_t structInc;

  if (!stackPopParams(3, ST_STRUCTURESTAT, &structInc, VAL_INT, &limit, VAL_INT, &player))
    return false;

  if (player >= MAX_PLAYERS)
  {
    Fatal("scrSetStructureLimits:player number is too high");
    return false;
  }

  if (structInc > numStructureStats)
  {
    Fatal("scrSetStructureLimits: Structure stat is too high - %d", structInc);
    return false;
  }

  if (limit < 0)
  {
    Fatal("scrSetStructureLimits: limit is less than zero - %d", limit);
    return false;
  }

  if (limit > LOTS_OF)
  {
    Fatal("scrSetStructureLimits: limit is too high - %d - must be less than %d", limit, LOTS_OF);
    return false;
  }

  STRUCTURE_LIMITS* psStructLimits = asStructLimits[player];
  psStructLimits[structInc].limit = static_cast<uint8_t>(limit);
  psStructLimits[structInc].globalLimit = static_cast<uint8_t>(limit);
  return true;
}


// multiplayer limit handler.
bool scrApplyLimitSet()
{
  applyLimitSet();
  return true;
}

// plays a sound for the specified player - only plays the sound if the 
// specified player = selectedPlayer
bool scrPlaySound(void)
{
  int32_t player, soundID;

  if (!stackPopParams(2, ST_SOUND, &soundID, VAL_INT, &player))
    return false;

  if (player >= MAX_PLAYERS)
  {
    Fatal("scrPlaySound:player number is too high");
    return false;
  }

  if (player == static_cast<int32_t>(selectedPlayer))
  {
    audio_QueueTrack(soundID);
    if (bInTutorial)
      audio_QueueTrack(ID_SOUND_OF_SILENCE);
  }
  return true;
}

// plays a sound for the specified player - only plays the sound if the 
// specified player = selectedPlayer - saves position
bool scrPlaySoundPos(void)
{
  int32_t player, soundID, iX, iY, iZ;

  if (!stackPopParams(5, ST_SOUND, &soundID, VAL_INT, &player, VAL_INT, &iX, VAL_INT, &iY, VAL_INT, &iZ))
    return false;

  if (player >= MAX_PLAYERS)
  {
    Fatal("scrPlaySoundPos:player number is too high");
    return false;
  }

  if (player == static_cast<int32_t>(selectedPlayer))
    audio_QueueTrackPos(soundID, iX, iY, iZ);
  return true;
}

/* add a text message to the top of the screen for the selected player*/
bool scrShowConsoleText(void)
{
  char* pText;
  int32_t player;

  if (!stackPopParams(2, ST_TEXTSTRING, &pText, VAL_INT, &player))
    return false;

  if (player >= MAX_PLAYERS)
  {
    Fatal("scrAddConsoleText:player number is too high");
    return false;
  }

  if (player == static_cast<int32_t>(selectedPlayer))
  {
    permitNewConsoleMessages(true);
    addConsoleMessage(pText, CENTRE_JUSTIFY);
  }

  return true;
}

/* add a text message to the top of the screen for the selected player*/
bool scrAddConsoleText(void)
{
  char* pText;
  int32_t player;

  if (!stackPopParams(2, ST_TEXTSTRING, &pText, VAL_INT, &player))
    return false;

  if (player >= MAX_PLAYERS)
  {
    Fatal("scrAddConsoleText:player number is too high");
    return false;
  }

  if (player == static_cast<int32_t>(selectedPlayer))
  {
    permitNewConsoleMessages(true);
    setConsolePermanence(true,true);
    addConsoleMessage(pText, CENTRE_JUSTIFY);
    permitNewConsoleMessages(false);
  }

  return true;
}


/* add a text message to the top of the screen for the selected player - without clearing whats there*/
bool scrTagConsoleText(void)
{
  char* pText;
  int32_t player;

  if (!stackPopParams(2, ST_TEXTSTRING, &pText, VAL_INT, &player))
    return false;

  if (player >= MAX_PLAYERS)
  {
    Fatal("scrAddConsoleText:player number is too high");
    return false;
  }

  if (player == static_cast<int32_t>(selectedPlayer))
  {
    permitNewConsoleMessages(true);
    setConsolePermanence(true,false);
    addConsoleMessage(pText, CENTRE_JUSTIFY);
    permitNewConsoleMessages(false);
  }

  return true;
}

bool scrClearConsole(void)
{
  flushConsoleMessages();
  return (true);
}

//demo functions for turning the power on
bool scrTurnPowerOff(void)
{
  //powerCalculated = FALSE;
  powerCalc(false);

  return true;
}

//demo functions for turning the power off
bool scrTurnPowerOn(void)
{
  //powerCalculated = TRUE;
  powerCalc(true);

  return true;
}

//flags when the tutorial is over so that console messages can be turned on again
bool scrTutorialEnd(void)
{
  initConsoleMessages();
  return true;
}

//checks to see if there are any droids for the specified player
bool scrAnyDroidsLeft(void)
{
  int32_t player;

  if (!stackPopParams(1, VAL_INT, &player))
    return false;

  if (player >= MAX_PLAYERS)
  {
    Fatal("scrAnyUnitsLeft:player number is too high");
    return false;
  }

  //check the players list for any droid
  bool droidsLeft = true;
  if (apsDroidLists[player].empty())
    droidsLeft = false;

  if (!stackPushResult(VAL_BOOL, droidsLeft))
    return false;

  return true;
}

//function to call when the game is over, plays a message then does game over stuff.
//
bool scrGameOverMessage(void)
{
  int32_t gameOver;
  int32_t msgType, player;
  VIEWDATA* psViewData;

  if (!stackPopParams(4, ST_INTMESSAGE, &psViewData, VAL_INT, &msgType, VAL_INT, &player, VAL_BOOL, &gameOver))
    return false;

  if (player >= MAX_PLAYERS)
  {
    Fatal("scrGameOverMessage:player number is too high");
    return false;
  }

  //create the message
  MESSAGE* psMessage = addMessage(msgType, false, player);

  ASSERT_TEXT(msgType != MSG_PROXIMITY, "scrGameOverMessage: Bad message type (MSG_PROXIMITY)");

  if (psMessage)
  {
    //set the data
    psMessage->pViewData = (MSG_VIEWDATA*)psViewData;
    displayImmediateMessage(psMessage);
    stopReticuleButtonFlash(IDRET_INTEL_MAP);

    //we need to set this here so the VIDEO_QUIT callback is not called
    setScriptWinLoseVideo(gameOver ? PLAY_WIN : PLAY_LOSE);
  }

  //this now called when the video Quit is processed
  //displayGameOver(gameOver);

  return true;
}

//function to call when the game is over
bool scrGameOver(void)
{
  int32_t gameOver;

  if (!stackPopParams(1, VAL_BOOL, &gameOver))
    return false;

  return true;
}

bool scrAnyFactoriesLeft(void)
{
  int32_t player;

  if (!stackPopParams(1, VAL_INT, &player))
    return false;

  if (player >= MAX_PLAYERS)
  {
    Fatal("scrAnyFactorysLeft:player number is too high");
    return false;
  }

  //check the players list for any structures
  bool result = false;
  if (apsStructLists[player])
    for (STRUCTURE* psCurr : apsStructLists[player])
      //			if (psCurr->pStructureType->type	== REF_FACTORY ||
      //				psCurr->pStructureType->type == REF_CYBORG_FACTORY ||
      //				psCurr->pStructureType->type == REF_VTOL_FACTORY )
      if (StructIsFactory(psCurr))
      {
        result = true;
        break;
      }

  if (!stackPushResult(VAL_BOOL, result))
    return false;

  return true;
}

//checks to see if there are any structures (except walls) for the specified player
bool scrAnyStructButWallsLeft(void)
{
  int32_t player;

  if (!stackPopParams(1, VAL_INT, &player))
    return false;

  if (player >= MAX_PLAYERS)
  {
    Fatal("scrAnyStructuresButWallsLeft:player number is too high");
    return false;
  }

  //check the players list for any structures
  bool structuresLeft = true;
  if (apsStructLists[player].empty())
    structuresLeft = false;
  else
  {
    structuresLeft = false;
    for (STRUCTURE* psCurr : apsStructLists[player])
      if (psCurr->pStructureType->type != REF_WALL && psCurr->pStructureType->type != REF_WALLCORNER)
      {
        structuresLeft = true;
        break;
      }
  }

  if (!stackPushResult(VAL_BOOL, structuresLeft))
    return false;

  return true;
}

// set the retreat point for a player
bool scrSetRetreatPoint(void)
{
  int32_t player, x, y;

  if (!stackPopParams(3, VAL_INT, &player, VAL_INT, &x, VAL_INT, &y))
    return false;

  if (player >= MAX_PLAYERS)
  {
    Fatal("scrSetRetreatPoint: player out of range");
    return false;
  }
  if (x < 0 || x >= static_cast<int32_t>(mapWidth) * TILE_UNITS || y < 0 || y >= static_cast<int32_t>(mapHeight) * TILE_UNITS)
  {
    Fatal("scrSetRetreatPoint: coords off map");
    return false;
  }

  asRunData[player].sPos.x = x;
  asRunData[player].sPos.y = y;

  return true;
}

// set the retreat force level
bool scrSetRetreatForce(void)
{
  int32_t player, level;

  if (!stackPopParams(2, VAL_INT, &player, VAL_INT, &level))
    return false;

  if (player >= MAX_PLAYERS)
  {
    Fatal("scrSetRetreatForce: player out of range");
    return false;
  }

  if (level > 100 || level < 0)
  {
    Fatal("scrSetRetreatForce: level out of range");
    return false;
  }

  // count up the current number of droids
  int32_t numDroids = 0;
  for (DROID* psCurr : apsDroidLists[player])
    numDroids += 1;

  asRunData[player].forceLevel = static_cast<uint8_t>(level * numDroids / 100);

  return true;
}

// set the retreat leadership
bool scrSetRetreatLeadership(void)
{
  int32_t player, level;

  if (!stackPopParams(2, VAL_INT, &player, VAL_INT, &level))
    return false;

  if (player >= MAX_PLAYERS)
  {
    Fatal("scrSetRetreatLeadership: player out of range");
    return false;
  }

  if (level > 100 || level < 0)
  {
    Fatal("scrSetRetreatLeadership: level out of range");
    return false;
  }

  asRunData[player].leadership = static_cast<uint8_t>(level);

  return true;
}

// set the retreat point for a group
bool scrSetGroupRetreatPoint(void)
{
  int32_t x, y;
  DROID_GROUP* psGroup;

  if (!stackPopParams(3, ST_GROUP, &psGroup, VAL_INT, &x, VAL_INT, &y))
    return false;

  if (x < 0 || x >= static_cast<int32_t>(mapWidth) * TILE_UNITS || y < 0 || y >= static_cast<int32_t>(mapHeight) * TILE_UNITS)
  {
    Fatal("scrSetRetreatPoint: coords off map");
    return false;
  }

  psGroup->sRunData.sPos.x = x;
  psGroup->sRunData.sPos.y = y;

  return true;
}

bool scrSetGroupRetreatForce(void)
{
  int32_t level;
  DROID_GROUP* psGroup;

  if (!stackPopParams(2, ST_GROUP, &psGroup, VAL_INT, &level))
    return false;

  if (level > 100 || level < 0)
  {
    Fatal("scrSetRetreatForce: level out of range");
    return false;
  }

  // count up the current number of droids
  int32_t numDroids = 0;
  for (DROID* psCurr = psGroup->psList; psCurr; psCurr = psCurr->psGrpNext)
    numDroids += 1;

  psGroup->sRunData.forceLevel = static_cast<uint8_t>(level * numDroids / 100);

  return true;
}

// set the retreat health level
bool scrSetRetreatHealth(void)
{
  int32_t player, health;

  if (!stackPopParams(2, VAL_INT, &player, VAL_INT, &health))
    return false;

  if (player >= MAX_PLAYERS)
  {
    Fatal("scrSetHealthForce: player out of range");
    return false;
  }

  if (health > 100 || health < 0)
  {
    Fatal("scrSetHealthForce: health out of range");
    return false;
  }

  asRunData[player].healthLevel = static_cast<uint8_t>(health);

  return true;
}

bool scrSetGroupRetreatHealth(void)
{
  int32_t health;
  DROID_GROUP* psGroup;

  if (!stackPopParams(2, ST_GROUP, &psGroup, VAL_INT, &health))
    return false;

  if (health > 100 || health < 0)
  {
    Fatal("scrSetGroupRetreatHealth: health out of range");
    return false;
  }

  psGroup->sRunData.healthLevel = static_cast<uint8_t>(health);

  return true;
}

// set the retreat leadership
bool scrSetGroupRetreatLeadership(void)
{
  int32_t level;
  DROID_GROUP* psGroup;

  if (!stackPopParams(2, ST_GROUP, &psGroup, VAL_INT, &level))
    return false;

  if (level > 100 || level < 0)
  {
    Fatal("scrSetRetreatLeadership: level out of range");
    return false;
  }

  psGroup->sRunData.leadership = static_cast<uint8_t>(level);

  return true;
}

//start a Mission - the missionType is ignored now - gets it from the level data ***********
bool scrStartMission(void)
{
  char* pGame;
  int32_t missionType;
  LEVEL_DATASET* psNewLevel;

  if (!stackPopParams(2, VAL_INT, &missionType, ST_LEVEL, &pGame))
    return false;

  //if (missionType > MISSION_NONE)
  if (missionType > LDS_NONE)
  {
    Fatal("Invalid Mission Type");
    return false;
  }

  // check the last mission got finished
  /*if (mission.type != MISSION_NONE)
  {
    DBMB(("scrStartMission: old mission incomplete\n   ending mission with success"));
    endMission(TRUE);
  }*/

  // tell the loop that a new level has to be loaded up - not yet!
  //loopNewLevel = TRUE;
  strcpy(pLevelName, pGame);

  // find the level dataset
  if (!levFindDataSet(pGame, &psNewLevel))
  {
    Fatal("scrStartMission: couldn't find level data");
    return false;
  }

  //set the mission rolling...
  nextMissionType = psNewLevel->type;
  loopMissionState = LMS_CLEAROBJECTS;

  return true;
}

//set Snow (enable disable snow)
bool scrSetSnow(void)
{
  int32_t bState;

  if (!stackPopParams(1, VAL_BOOL, &bState))
    return false;

  if (bState)
    atmosSetWeatherType(WT_SNOWING);
  else
    atmosSetWeatherType(WT_NONE);
  return true;
}

//set Rain (enable disable Rain)
bool scrSetRain(void)
{
  int32_t bState;

  if (!stackPopParams(1, VAL_BOOL, &bState))
    return false;

  if (bState)
    atmosSetWeatherType(WT_RAINING);
  else
    atmosSetWeatherType(WT_NONE);
  return true;
}

//set Background Fog (replace fade out with fog)
bool scrSetBackgroundFog(void)
{
  int32_t bState;

  if (!stackPopParams(1, VAL_BOOL, &bState))
    return false;
  //jps 17 feb 99 just set the status let other code worry about fogEnable/reveal
  if (bState)//true, so go to false
  {
    //restart fog if it was off
    if ((fogStatus == 0) && war_GetFog() && !(bMultiPlayer && game.fog))
      Renderer::EnableFog(true);
    fogStatus |= FOG_BACKGROUND;//set lowest bit of 3
  }
  else
  {
    fogStatus &= FOG_FLAGS - FOG_BACKGROUND;//clear middle bit of 3
    //disable fog if it longer used
    if (fogStatus == 0)
    {
      Renderer::SetFogEnabled(false);
      Renderer::EnableFog(false);
    }
  }

  /* jps 17 feb 99
    if(getRevealStatus())		// fog'o war enabled
    {
      Renderer::SetFogEnabled(FALSE);
      Renderer::EnableFog(FALSE);
  //		fogStatus = 0;
      return TRUE;
    }
  
    if (bState)//true, so go to false
    {
      if (war_GetFog())
      {
        //restart fog if it was off
        if (fogStatus == 0)
        {
          Renderer::EnableFog(TRUE);
        }
        fogStatus |= FOG_BACKGROUND;//set lowest bit of 3
      }
    }
    else
    {
      if (war_GetFog())
      {
        fogStatus &= FOG_FLAGS-FOG_BACKGROUND;//clear middle bit of 3
        //disable fog if it longer used
        if (fogStatus == 0)
        {
          Renderer::SetFogEnabled(FALSE);
          Renderer::EnableFog(FALSE);
        }
      }
    }
  */
  return true;
}

//set Depth Fog (gradual fog from mid range to edge of world)
bool scrSetDepthFog(void)
{
  int32_t bState;

  if (!stackPopParams(1, VAL_BOOL, &bState))
    return false;
  //jps 17 feb 99 just set the status let other code worry about fogEnable/reveal
  if (bState)//true, so go to false
  {
    //restart fog if it was off
    if ((fogStatus == 0) && war_GetFog())
      Renderer::EnableFog(true);
    fogStatus |= FOG_DISTANCE;//set lowest bit of 3
  }
  else
  {
    fogStatus &= FOG_FLAGS - FOG_DISTANCE;//clear middle bit of 3
    //disable fog if it longer used
    if (fogStatus == 0)
    {
      Renderer::SetFogEnabled(false);
      Renderer::EnableFog(false);
    }
  }

  /* jps 17 feb 99	if(getRevealStatus())		// fog'o war enabled
    {	
      Renderer::SetFogEnabled(FALSE);
      Renderer::EnableFog(FALSE);
  //		fogStatus = 0;
      return TRUE;
    }
  
    if (bState)//true, so go to false
    {
      if (war_GetFog())
      {
        //restart fog if it was off
        if (fogStatus == 0)
        {
          Renderer::EnableFog(TRUE);
        }
        fogStatus |= FOG_DISTANCE;//set lowest bit of 3
      }
    }
    else
    {
      if (war_GetFog())
      {
        fogStatus &= FOG_FLAGS-FOG_DISTANCE;//clear middle bit of 3
        //disable fog if it longer used
        if (fogStatus == 0)
        {
          Renderer::SetFogEnabled(FALSE);
          Renderer::EnableFog(FALSE);
        }
      }
    }
  */
  return true;
}

//set Mission Fog colour, may be modified by weather effects
bool scrSetFogColour(void)
{
  int32_t red, green, blue;
  int32_t scrFogColour;

  if (!stackPopParams(3, VAL_INT, &red, VAL_INT, &green, VAL_INT, &blue))
    return false;

  //	if (pie_GetRenderEngine() == ENGINE_GLIDE)
  //	{
  red &= 0xff;
  green &= 0xff;
  blue &= 0xff;
  scrFogColour = ((red << 16) + (green << 8) + blue);
  Renderer::SetFogColor(scrFogColour);
  //	}
  return true;
}

// test function to test variable references
bool scrRefTest(void)
{
  int32_t Num = 0;

  if (!stackPopParams(1, VAL_INT, Num))
  {
    return false;
  }

  DebugTrace("scrRefTest: num: {} \n", Num);

  return true;
}

// is player a human or computer player? (multiplayer only)
bool scrIsHumanPlayer(void)
{
  int32_t player;

  if (!stackPopParams(1, VAL_INT, &player))
    return false;

  if (!stackPushResult(VAL_BOOL, isHumanPlayer(player)))
    return false;

  return true;
}

// Set an alliance between two players
bool scrCreateAlliance(void)
{
  int32_t player1, player2;

  if (!stackPopParams(2, VAL_INT, &player1, VAL_INT, &player2))
    return false;

  if (player1 < 0 || player1 >= MAX_PLAYERS || player2 < 0 || player2 >= MAX_PLAYERS)
  {
    Fatal("scrCreateAlliance: player out of range");
    return false;
  }

  if (bMultiPlayer)
    if (game.alliance == NO_ALLIANCES || player1 >= game.maxPlayers || player2 >= game.maxPlayers)
      return true;

  formAlliance(player1, player2,true,false);

  /*
  #ifdef _WIN32	
    if(bMultiPlayer) 
    {
  
      if(game.alliance==NO_ALLIANCES || player1 >= game.maxPlayers || player2>=game.maxPlayers)
      {
        return TRUE;
      }
  
      if(alliances[player1][player2] != ALLIANCE_FORMED)
      {
  #ifdef _DEBUG
        CONPRINTF(ConsoleString,(ConsoleString,"%d and %d form an alliance.",player1,player2));
  #endif
        sendAlliance((uint8_t)player1,(uint8_t)player2,ALLIANCE_FORMED,0);
      }
    }
  #endif
  
    alliances[player1][player2] = ALLIANCE_FORMED;
    alliances[player2][player1] = ALLIANCE_FORMED;
  */
  return true;
}


// offer an alliance
bool scrOfferAlliance(void)
{
  int32_t player1, player2;
  if (!stackPopParams(2, VAL_INT, &player1, VAL_INT, &player2))
    return false;
  if (game.alliance == NO_ALLIANCES || player1 < 0 || player1 >= MAX_PLAYERS || player2 < 0 || player2 >= MAX_PLAYERS)
  {
    Fatal("scrCreateAlliance: player out of range");
    return false;
  }

  requestAlliance(player1, player2,true,true);
  return true;
}

// Break an alliance between two players
bool scrBreakAlliance(void)
{
  int32_t player1, player2;

  if (!stackPopParams(2, VAL_INT, &player1, VAL_INT, &player2))
    return false;

  if (player1 < 0 || player1 >= MAX_PLAYERS || player2 < 0 || player2 >= MAX_PLAYERS)
  {
    Fatal("scrCreateAlliance: player out of range");
    return false;
  }
  /*
  if(bMultiPlayer)
    {
    
  
      if(alliances[player1][player2] != ALLIANCE_BROKEN)
      {
        CONPRINTF(ConsoleString,(ConsoleString,"%d and %d break alliance.",player1,player2));
        sendAlliance((uint8_t)player1,(uint8_t)player2,ALLIANCE_BROKEN,0);
      }
  }
  */

  if (bMultiPlayer)
  {
    if (game.alliance == NO_ALLIANCES || player1 >= game.maxPlayers || player2 >= game.maxPlayers)
      return true;
    breakAlliance(player1, player2,true,true);
  }
  else
    breakAlliance(player1, player2,false,true);
  /*
	alliances[player1][player2] = ALLIANCE_BROKEN;
	alliances[player2][player1] = ALLIANCE_BROKEN;
*/
  return true;
}

// Multiplayer relevant scriptfuncs
// returns true if 2 or more players are in alliance.
bool scrAllianceExists(void)
{
  for (uint32_t i = 0; i < MAX_PLAYERS; i++)
    for (uint32_t j = 0; j < MAX_PLAYERS; j++)
      if (alliances[i][j] == ALLIANCE_FORMED)
      {
        if (!stackPushResult(VAL_BOOL, true))
          return false;
        return true;
      }


  if (!stackPushResult(VAL_BOOL, false))
    return false;

  return true;
}

bool scrAllianceExistsBetween(void)
{
  uint32_t i, j;

  if (!stackPopParams(2, VAL_INT, &i, VAL_INT, &j))
    return false;
  if (alliances[i][j] == ALLIANCE_FORMED)
  {
    if (!stackPushResult(VAL_BOOL, true))
      return false;
    return true;
  }

  if (!stackPushResult(VAL_BOOL, false))
    return false;

  return true;
}

bool scrPlayerInAlliance(void)
{
  uint32_t player;

  if (!stackPopParams(1, VAL_INT, &player))
    return false;

  for (uint32_t j = 0; j < MAX_PLAYERS; j++)
    if (alliances[player][j] == ALLIANCE_FORMED)
    {
      if (!stackPushResult(VAL_BOOL, true))
        return false;
      return true;
    }
  if (!stackPushResult(VAL_BOOL, false))
    return false;

  return true;
}

// returns true if a single alliance is dominant.
bool scrDominatingAlliance(void)
{
  for (uint32_t i = 0; i < MAX_PLAYERS; i++)
    for (uint32_t j = 0; j < MAX_PLAYERS; j++)
      if (isHumanPlayer(j) && isHumanPlayer(i) && i != j && alliances[i][j] != ALLIANCE_FORMED)
      {
        if (!stackPushResult(VAL_BOOL, false))
          return false;
        return true;
      }


  if (!stackPushResult(VAL_BOOL, true))
    return false;

  return true;
}

bool scrMyResponsibility(void)
{
  int32_t player;

  if (!stackPopParams(1, VAL_INT, &player))
    return false;
  if (myResponsibility(player))
  {
    if (!stackPushResult(VAL_BOOL, true))
      return false;
  }
  else
  {
    if (!stackPushResult(VAL_BOOL, false))
      return false;
  }

  return true;
}

/*checks to see if a structure of the type specified exists within the 
specified range of an XY location */
bool scrStructureBuiltInRange(void)
{
  int32_t player, index, x, y, range;
  STRUCTURE* psCurr;

  if (!stackPopParams(5, ST_STRUCTURESTAT, &index, VAL_INT, &x, VAL_INT, &y, VAL_INT, &range, VAL_INT, &player))
    return false;

  if (player >= MAX_PLAYERS)
  {
    Fatal("scrStructureBuiltInRange:player number is too high");
    return false;
  }

  if (x < 0 || (x >> TILE_SHIFT) > static_cast<int32_t>(mapWidth))
  {
    Fatal("scrStructureBuiltInRange : invalid X coord");
    return false;
  }
  if (y < 0 || (y >> TILE_SHIFT) > static_cast<int32_t>(mapHeight))
  {
    ASSERT_TEXT(false,"scrStructureBuiltInRange : invalid Y coord");
    return false;
  }
  if (index < 0 || index > static_cast<int32_t>(numStructureStats))
  {
    Fatal("scrStructureBuiltInRange : Invalid structure stat");
    return false;
  }
  if (range < 0)
  {
    Fatal("scrStructureBuiltInRange : Rnage is less than zero");
    return false;
  }

  //now look through the players list of structures to see if this type 
  //exists within range
  STRUCTURE_STATS* psTarget = &asStructureStats[index];
  int32_t rangeSquared = range * range;
  bool found = false;
  psCurr = nullptr;
  for (STRUCTURE* psCheck : apsStructLists[player])
  {
    psCurr = psCheck;
    int32_t xdiff = static_cast<int32_t>(psCurr->x) - x;
    int32_t ydiff = static_cast<int32_t>(psCurr->y) - y;
    if (xdiff * xdiff + ydiff * ydiff <= rangeSquared)
    {
      if (strcmp(psCurr->pStructureType->pName, psTarget->pName) == 0)
        if (psCurr->status == SS_BUILT)
        {
          found = true;
          break;
        }
    }
  }
  //make sure pass NULL back if not got one
  if (!found)
    psCurr = nullptr;

  if (!stackPushResult(static_cast<INTERP_TYPE>(ST_STRUCTURE), (uint32_t)psCurr))
    return false;

  return true;
}

// generate a random number
bool scrRandom(void)
{
  int32_t range, result;

  if (!stackPopParams(1, VAL_INT, &range))
    return false;

  if (range == 0)
    result = 0;
  else if (range > 0)
    result = rand() % range;
  else
    result = rand() % (-range);

  if (!stackPushResult(VAL_INT, result))
    return false;

  return true;
}

// randomise the random number seed
bool scrRandomiseSeed(void)
{
  srand(static_cast<uint32_t>(::clock()));

  return true;
}

//explicitly enables a research topic
bool scrEnableResearch(void)
{
  int32_t player;
  RESEARCH* psResearch;

  if (!stackPopParams(2, ST_RESEARCH, &psResearch, VAL_INT, &player))
    return false;

  if (player >= MAX_PLAYERS)
  {
    Fatal("scrEnableResearch:player number is too high");
    return false;
  }

  if (!enableResearch(psResearch, player))
    return false;
  return true;
}

//acts as if the research topic was completed - used to jump into the tree
bool scrCompleteResearch(void)
{
  int32_t player;
  RESEARCH* psResearch;

  if (!stackPopParams(2, ST_RESEARCH, &psResearch, VAL_INT, &player))
    return false;

  if (player >= MAX_PLAYERS)
  {
    Fatal("scrCompleteResearch:player number is too high");
    return false;
  }

  if (psResearch == nullptr)
  {
    Fatal("scrCompleteResearch: no such research topic");
    return false;
  }

  uint32_t researchIndex = psResearch - asResearch;
  if (researchIndex > numResearch)
  {
    Fatal("scrCompleteResearch: invalid research index");
    return false;
  }

  researchResult(researchIndex, player, false);

  if (bMultiPlayer && (gameTime > 2))
    SendResearch(player, researchIndex);

  return true;
}

// This routine used to start just a reticule button flashing
//   .. now it starts any button flashing (awaiting implmentation from widget library)
bool scrFlashOn(void)
{
  int32_t button;

  if (!stackPopParams(1, VAL_INT, &button))
    return false;
  // For the time being ... we will perform the old code for the reticule ...
  if (button >= IDRET_OPTIONS && button <= IDRET_CANCEL)
  {
    flashReticuleButton(button);
    return true;
  }

  if (widgGetFromID(psWScreen, button) != nullptr)
    widgSetButtonFlash(psWScreen, button);
  return true;
}

// stop a generic button flashing
bool scrFlashOff(void)
{
  int32_t button;

  if (!stackPopParams(1, VAL_INT, &button))
    return false;
  if (button >= IDRET_OPTIONS && button <= IDRET_CANCEL)
  {
    stopReticuleButtonFlash(button);
    return true;
  }

  if (widgGetFromID(psWScreen, button) != nullptr)
    widgClearButtonFlash(psWScreen, button);
  return true;
}

//set the initial power level settings for a player
bool scrSetPowerLevel(void)
{
  int32_t player, power;

  if (!stackPopParams(2, VAL_INT, &power, VAL_INT, &player))
    return false;

  if (player >= MAX_PLAYERS)
  {
    Fatal("scrSetPowerLevel:player number is too high");
    return false;
  }

  setPlayerPower(power, player);

  return true;
}

//add some power for a player
bool scrAddPower(void)
{
  int32_t player, power;

  if (!stackPopParams(2, VAL_INT, &power, VAL_INT, &player))
    return false;

  if (player >= MAX_PLAYERS)
  {
    Fatal("scrAddPower:player number is too high");
    return false;
  }

  addPower(player, power);

  return true;
}

/*set the landing Zone position for the map - this is for player 0. Can be 
scrapped and replaced by setNoGoAreas, left in for compatibility*/
bool scrSetLandingZone(void)
{
  int32_t x1, x2, y1, y2;

  if (!stackPopParams(4, VAL_INT, &x1, VAL_INT, &y1, VAL_INT, &x2, VAL_INT, &y2))
    return false;

  //check the values - check against max possible since can set in one mission for the next
  //if (x1 > (SDWORD)mapWidth)
  if (x1 > MAP_MAXWIDTH)
  {
    Fatal("scrSetLandingZone: x1 is greater than max mapWidth");
    return false;
  }
  //if (x2 > (SDWORD)mapWidth)
  if (x2 > MAP_MAXWIDTH)
  {
    Fatal("scrSetLandingZone: x2 is greater than max mapWidth");
    return false;
  }
  //if (y1 > (SDWORD)mapHeight)
  if (y1 > MAP_MAXHEIGHT)
  {
    Fatal("scrSetLandingZone: y1 is greater than max mapHeight");
    return false;
  }
  //if (y2 > (SDWORD)mapHeight)
  if (y2 > MAP_MAXHEIGHT)
  {
    Fatal("scrSetLandingZone: y2 is greater than max mapHeight");
    return false;
  }
  //check won't overflow!
  if (x1 > UINT8_MAX || y1 > UINT8_MAX || x2 > UINT8_MAX || y2 > UINT8_MAX)
  {
    Fatal("scrSetLandingZone: one coord is greater than %s", UINT8_MAX);
    return false;
  }

  setLandingZone(x1, y1, x2, y2);

  return true;
}

/*set the landing Zone position for the Limbo droids and adds the Limbo droids 
to the world at the location*/
bool scrSetLimboLanding(void)
{
  int32_t x1, x2, y1, y2;

  if (!stackPopParams(4, VAL_INT, &x1, VAL_INT, &y1, VAL_INT, &x2, VAL_INT, &y2))
    return false;

  //check the values - check against max possible since can set in one mission for the next
  //if (x1 > (SDWORD)mapWidth)
  if (x1 > MAP_MAXWIDTH)
  {
    Fatal("scrSetLimboLanding: x1 is greater than max mapWidth");
    return false;
  }
  //if (x2 > (SDWORD)mapWidth)
  if (x2 > MAP_MAXWIDTH)
  {
    Fatal("scrSetLimboLanding: x2 is greater than max mapWidth");
    return false;
  }
  //if (y1 > (SDWORD)mapHeight)
  if (y1 > MAP_MAXHEIGHT)
  {
    Fatal("scrSetLimboLanding: y1 is greater than max mapHeight");
    return false;
  }
  //if (y2 > (SDWORD)mapHeight)
  if (y2 > MAP_MAXHEIGHT)
  {
    Fatal("scrSetLimboLanding: y2 is greater than max mapHeight");
    return false;
  }
  //check won't overflow!
  if (x1 > UINT8_MAX || y1 > UINT8_MAX || x2 > UINT8_MAX || y2 > UINT8_MAX)
  {
    Fatal("scrSetLimboLanding: one coord is greater than %s", UINT8_MAX);
    return false;
  }

  setNoGoArea(x1, y1, x2, y2, LIMBO_LANDING);

  //this calls the Droids from the Limbo list onto the map
  placeLimboDroids();

  return true;
}

//initialises all the no go areas
bool scrInitAllNoGoAreas(void)
{
  initNoGoAreas();

  return true;
}

//set a no go area for the map - landing zones for the enemy, or player 0
bool scrSetNoGoArea(void)
{
  int32_t x1, x2, y1, y2, area;

  if (!stackPopParams(5, VAL_INT, &x1, VAL_INT, &y1, VAL_INT, &x2, VAL_INT, &y2, VAL_INT, &area))
    return false;

  if (area == LIMBO_LANDING)
  {
    Fatal("scrSetNoGoArea: Cannot set the Limbo Landing area with this function");
    return false;
  }

  //check the values - check against max possible since can set in one mission for the next
  //if (x1 > (SDWORD)mapWidth)
  if (x1 > MAP_MAXWIDTH)
  {
    Fatal("scrSetNoGoArea: x1 is greater than max mapWidth");
    return false;
  }
  //if (x2 > (SDWORD)mapWidth)
  if (x2 > MAP_MAXWIDTH)
  {
    Fatal("scrSetNoGoArea: x2 is greater than max mapWidth");
    return false;
  }
  //if (y1 > (SDWORD)mapHeight)
  if (y1 > MAP_MAXHEIGHT)
  {
    Fatal("scrSetNoGoArea: y1 is greater than max mapHeight");
    return false;
  }
  //if (y2 > (SDWORD)mapHeight)
  if (y2 > MAP_MAXHEIGHT)
  {
    Fatal("scrSetNoGoArea: y2 is greater than max mapHeight");
    return false;
  }
  //check won't overflow!
  if (x1 > UINT8_MAX || y1 > UINT8_MAX || x2 > UINT8_MAX || y2 > UINT8_MAX)
  {
    Fatal("scrSetNoGoArea: one coord is greater than %s", UINT8_MAX);
    return false;
  }

  if (area >= MAX_NOGO_AREAS)
  {
    Fatal("scrSetNoGoArea: max num of areas is %d", MAX_NOGO_AREAS);
    return false;
  }

  setNoGoArea(x1, y1, x2, y2, area);

  return true;
}

// set the zoom level for the radar
bool scrSetRadarZoom(void)
{
  int32_t level;

  if (!stackPopParams(1, VAL_INT, &level))
    return true;

  // MAX_RADARZOOM is different on PC and PSX
  if (level < 0 || level > 2)
  {
    Fatal("scrSetRadarZoom: zoom level out of range");
    return false;
  }


  SetRadarZoom(level);

  return true;
}

//set how long an offworld mission can last -1 = no limit
bool scrSetMissionTime(void)
{
  int32_t time;

  if (!stackPopParams(1, VAL_INT, &time))
    return false;

  time *= 100;

  //check not more than one hour - the mission timers cannot cope at present! - (visually)
  //if (time > 60*60*GAME_TICKS_PER_SEC)
  //check not more than 99 mins - the mission timers cannot cope at present! - (visually)
  //we're allowing up to 5 hours now!
  if (time > 5 * 60 * 60 * GAME_TICKS_PER_SEC)
  {
    ASSERT_TEXT(false,"The mission timer cannot be set to more than 99!");
    time = -1;
  }
  //store the value
  mission.time = time;
  setMissionCountDown();

  //add the timer to the interface
  if (mission.time >= 0)
  {
    mission.startTime = gameTime;
    addMissionTimerInterface();
  }
  else
  {
    //make sure its not up if setting to -1
    intRemoveMissionTimer();
    //make sure the cheat time is not set
    mission.cheatTime = 0;
  }

  return true;
}

// this returns how long is left for the current mission time is 1/100th sec - same units as passed in
bool scrMissionTimeRemaining(void)
{
  int32_t timeRemaining = mission.time - (gameTime - mission.startTime);

  if (timeRemaining < 0)
    timeRemaining = 0;
  else
    timeRemaining /= 100;

  if (!stackPushResult(VAL_INT, timeRemaining))
    return (false);
  return (true);
}

//set the time delay for reinforcements for an offworld mission
bool scrSetReinforcementTime(void)
{
  int32_t time;
  DROID* psDroid;

  if (!stackPopParams(1, VAL_INT, &time))
    return false;

  time *= 100;

  //check not more than one hour - the mission timers cannot cope at present!
  if (time != LZ_COMPROMISED_TIME && time > 60 * 60 * GAME_TICKS_PER_SEC)
  {
    ASSERT_TEXT(false,"The transport timer cannot be set to more than 1 hour!");
    time = -1;
  }

  //not interseted in this check any more -  AB 28/01/99
  //quick check of the value - don't check if time has not been set
  /*if (mission.time > 0 && time != LZ_COMPROMISED_TIME && time > mission.time)
  {
    DBMB(("scrSetReinforcementTime: reinforcement time greater than mission time!"));
  }*/
  //store the value
  mission.ETA = time;

  //if offworld or campaign change mission, then add the timer
  //if (mission.type == LDS_MKEEP || mission.type == LDS_MCLEAR || 
  //    mission.type == LDS_CAMCHANGE)
  if (missionCanReEnforce())
    addTransporterTimerInterface();

  //make sure the timer is not there if the reinforcement time has been set to < 0
  if (time < 0)
  {
    intRemoveTransporterTimer();
    /*only remove the launch if haven't got a transporter droid since the 
    scripts set the time to -1 at the between stage if there are not going 
    to be reinforcements on the submap  */
    psDroid = nullptr;
    for (DROID* psCheck : apsDroidLists[selectedPlayer])
      if (psCheck->droidType == DROID_TRANSPORTER)
      {
        psDroid = psCheck;
        break;
      }
    //if not found a transporter, can remove the launch button
    if (psDroid == nullptr)
      intRemoveTransporterLaunch();
  }

  return true;
}

// Sets all structure limits for a player to a specified value
bool scrSetAllStructureLimits(void)
{
  int32_t player, limit;

  if (!stackPopParams(2, VAL_INT, &limit, VAL_INT, &player))
    return false;

  if (player >= MAX_PLAYERS)
  {
    Fatal("scrSetStructureLimits:player number is too high");
    return false;
  }

  if (limit < 0)
  {
    Fatal("scrSetStructureLimits: limit is less than zero - %d", limit);
    return false;
  }

  if (limit > LOTS_OF)
  {
    Fatal("scrSetStructureLimits: limit is too high - %d - must be less than %d", limit, LOTS_OF);
    return false;
  }

  //set all the limits to the value specified
  STRUCTURE_LIMITS* psStructLimits = asStructLimits[player];
  for (uint32_t i = 0; i < numStructureStats; i++)
  {
    psStructLimits[i].limit = static_cast<uint8_t>(limit);
    psStructLimits[i].globalLimit = static_cast<uint8_t>(limit);
  }

  return true;
}

// clear all the console messages
bool scrFlushConsoleMessages(void)
{
  flushConsoleMessages();

  return true;
}

// Establishes the distance between two points - uses an approximation
bool scrDistanceTwoPts(void)
{
  int32_t x1, y1, x2, y2;

  if (!stackPopParams(4, VAL_INT, &x1, VAL_INT, &y1, VAL_INT, &x2, VAL_INT, &y2))
  {
    ASSERT_TEXT(false,"SCRIPT : Distance between two points - cannot get parameters");
    return (false);
  }

  /* Approximate the distance */
  int32_t retVal = dirtySqrt(x1, y1, x2, y2);

  if (!stackPushResult(VAL_INT, retVal))
  {
    ASSERT_TEXT(false,"SCRIPT : Distance between two points - cannot return result");
    return (false);
  }
  return (true);
}

// Returns whether two objects can see each other
bool scrLOSTwoBaseObjects(void)
{
  BASE_OBJECT* psSource,* psDest;
  int32_t bWallsBlock;
  int32_t retVal;

  if (!stackPopParams(3, ST_BASEOBJECT, &psSource, ST_BASEOBJECT, &psDest, VAL_BOOL, &bWallsBlock))
  {
    ASSERT_TEXT(false,"SCRIPT : scrLOSTwoBaseObjects - cannot get parameters");
    return (false);
  }

  if (bWallsBlock)
    retVal = visibleObjWallBlock(psSource, psDest);
  else
    retVal = visibleObject(psSource, psDest);

  if (!stackPushResult(VAL_BOOL, retVal))
  {
    ASSERT_TEXT(false,"SCRIPT : scrLOSTwoBaseObjects - cannot return result");
    return (false);
  }
  return (true);
}

// Destroys all structures within a certain bounding area.
bool scrDestroyStructuresInArea(void)
{
  int32_t x1, y1, x2, y2;
  uint32_t typeRef;
  uint32_t player;
  int32_t bVisible, bTakeFeatures;
  int32_t sX, sY;

  if (!stackPopParams(8, VAL_INT, &player, VAL_INT, &typeRef, VAL_INT, &x1, VAL_INT, &y1, VAL_INT, &x2, VAL_INT, &y2, VAL_BOOL, &bVisible, VAL_BOOL,
                      &bTakeFeatures))
  {
    ASSERT_TEXT(false,"SCRIPT : scrDestroyStructuresInArea - Cannot get parameters");
    return (false);
  }

  if (player >= MAX_PLAYERS)
    ASSERT_TEXT(false,"Player number too high in scrDestroyStructuresInArea");

  std::vector<STRUCTURE*> structSnapshot(apsStructLists[player].begin(), apsStructLists[player].end());
  for (STRUCTURE* psStructure : structSnapshot)
  {
    sX = psStructure->x;
    sY = psStructure->y;

    if (psStructure->pStructureType->type == typeRef)
      if (sX >= x1 && sX <= x2 && sY >= y1 && sY <= y2)
      {
        if (bVisible)
          destroyStruct(psStructure);
        else
          removeStruct(psStructure, true);
      }
  }

  if (bTakeFeatures)
  {
    std::vector<FEATURE*> featSnapshot(apsFeatureLists[0].begin(), apsFeatureLists[0].end());
    for (FEATURE* psFeature : featSnapshot)
    {
      sX = psFeature->x;
      sY = psFeature->y;

      if (psFeature->psStats->subType == FEAT_BUILDING)
        //		(psFeature->psStats->subType != FEAT_OIL_DRUM) &&
        //		(psFeature->psStats->subType != FEAT_OIL_RESOURCE) )

        if (sX >= x1 && sX <= x2 && sY >= y1 && sY <= y2)
        {
          if (bVisible)
            destroyFeature(psFeature);
          else
            removeFeature(psFeature);
        }
    }
  }
  return (true);
}

// Returns a value representing the threat from droids in a given area
bool scrThreatInArea(void)
{
  int32_t x1, y1, x2, y2;
  int32_t ldThreat, mdThreat, hdThreat;
  uint32_t playerLooking, playerTarget;
  int32_t bVisible;

  if (!stackPopParams(10, VAL_INT, &playerLooking, VAL_INT, &playerTarget, VAL_INT, &x1, VAL_INT, &y1, VAL_INT, &x2, VAL_INT, &y2, VAL_INT, &ldThreat,
                      VAL_INT, &mdThreat, VAL_INT, &hdThreat, VAL_BOOL, &bVisible))
  {
    ASSERT_TEXT(false,"SCRIPT : scrThreatInArea - Cannot get parameters");
    return (false);
  }

  if (playerLooking >= MAX_PLAYERS || playerTarget >= MAX_PLAYERS)
  {
    ASSERT_TEXT(false,"Player number too high in scrThreatInArea");
    return (false);
  }

  int32_t totalThreat = 0;

  for (DROID* psDroid : apsDroidLists[playerTarget])
  {
    if (psDroid->droidType != DROID_WEAPON && psDroid->droidType != DROID_PERSON && psDroid->droidType != DROID_CYBORG && psDroid->droidType !=
      DROID_CYBORG_SUPER)
      continue;

    int32_t dX = psDroid->x;
    int32_t dY = psDroid->y;
    /* Do we care if the droid is visible or not */
    if (bVisible ? psDroid->visible[playerLooking] : true)
      /* Have we found a droid in this area */
      if (dX >= x1 && dX <= x2 && dY >= y1 && dY <= y2)
        switch ((&asBodyStats[psDroid->asBits[COMP_BODY].nStat])->size)
        {
          case SIZE_LIGHT:
            totalThreat += ldThreat;
            break;
          case SIZE_MEDIUM:
            totalThreat += mdThreat;
            break;
          case SIZE_HEAVY:
          case SIZE_SUPER_HEAVY:
            totalThreat += hdThreat;
            break;
          default: Fatal("Weird droid size in threat assessment");
            break;
        }
  }
  //	DBPRINTF(("scrThreatInArea: returning %d\n", totalThreat));
  if (!stackPushResult(VAL_INT, totalThreat))
  {
    ASSERT_TEXT(false,"SCRIPT : Cannot push result in scrThreatInArea");
    return (false);
  }
  return (true);
}

// returns the nearest gateway bottleneck to a specified point
bool scrGetNearestGateway(void)
{
  int32_t x, y;
  int32_t retY;
  int32_t* rX,* rY;

  if (!stackPopParams(4, VAL_INT, &x, VAL_INT, &y, VAL_REF | VAL_INT, &rX, VAL_REF | VAL_INT, &rY))
  {
    ASSERT_TEXT(false,"SCRIPT : Cannot get parameters for scrGetNearestGateway");
    return (false);
  }

  if (x < 0 || x > static_cast<int32_t>(mapWidth) || y < 0 || y > static_cast<int32_t>(mapHeight))
  {
    ASSERT_TEXT(false,"SCRIPT : Invalid coordinates in getNearestGateway");
    return (false);
  }

  if (psGateways == nullptr)
  {
    ASSERT_TEXT(false,"SCRIPT : No gateways found in getNearestGatway");
    return (false);
  }

  uint32_t nearestSoFar = UINT32_MAX;
  int32_t retX = retY = 0;
  bool success = false;
  for (GATEWAY* psGateway = psGateways; psGateway; psGateway = psGateway->psNext)
  {
    /* Get gateway midpoint */
    int32_t gX = (psGateway->x1 + psGateway->x2) / 2;
    int32_t gY = (psGateway->y1 + psGateway->y2) / 2;

    /* Estimate the distance to it */
    uint32_t dist = dirtySqrt(x, y, gX, gY);

    /* Is it best we've found? */
    if (dist < nearestSoFar)
    {
      success = true;
      /* Yes, then keep a record of it */
      nearestSoFar = dist;
      retX = gX;
      retY = gY;
    }
  }

  *rX = retX;
  *rY = retY;

  if (!stackPushResult(VAL_BOOL, success))
  {
    ASSERT_TEXT(false,"SCRIPT : Cannot return result for stackPushResult");
    return (false);
  }

  return (true);
}

bool scrSetWaterTile(void)
{
  uint32_t tileNum;

  if (!stackPopParams(1, VAL_INT, &tileNum))
  {
    ASSERT_TEXT(false,"SCRIPT : Cannot get parameter for scrSetWaterTile");
    return (false);
  }

  if (tileNum > 96)
  {
    ASSERT_TEXT(false,"SCRIPT : Water tile number too high in scrSetWaterTile");
    return (false);
  }

  setUnderwaterTile(tileNum);
  return (true);
}

bool scrSetRubbleTile(void)
{
  uint32_t tileNum;

  if (!stackPopParams(1, VAL_INT, &tileNum))
  {
    ASSERT_TEXT(false,"SCRIPT : Cannot get parameter for scrSetRubbleTile");
    return (false);
  }

  if (tileNum > 96)
  {
    ASSERT_TEXT(false,"SCRIPT : Rubble tile number too high in scrSetWaterTile");
    return (false);
  }

  setRubbleTile(tileNum);
  return (true);
}

bool scrSetCampaignNumber(void)
{
  uint32_t campaignNumber;

  if (!stackPopParams(1, VAL_INT, &campaignNumber))
  {
    ASSERT_TEXT(false,"SCRIPT : Cannot get parameter for scrSetCampaignNumber");
    return (false);
  }

  setCampaignNumber(campaignNumber);
  return (true);
}

bool scrGetUnitCount(void) { return true; }


// Tests whether a structure has a certain module for a player. Tests whether any structure
// has this module if structure is null
bool scrTestStructureModule(void)
{
  int32_t player, refId;
  STRUCTURE* psStructure;

  if (!stackPopParams(3, VAL_INT, &player, ST_STRUCTURE, &psStructure, VAL_INT, &refId))
  {
    ASSERT_TEXT(false,"SCRIPT : Cannot get parameters in scrTestStructureModule");
    return (false);
  }

  if (player >= MAX_PLAYERS)
  {
    ASSERT_TEXT(false,"SCRIPT : Player number too high in scrTestStructureModule");
    return (false);
  }

  /* Nothing yet */
  bool bFound = false;

  /* Check the specified case first */
  if (psStructure)
  {
    if (structHasModule(psStructure))
      bFound = true;
  }
  /* psStructure was NULL - so test the general case */
  else
  {
    // Search them all, but exit if we get one!!
    bFound = false;
    for (STRUCTURE* psStruct : apsStructLists[player])
      if (structHasModule(psStruct))
      {
        bFound = true;
        break;
      }
  }

  /* Send back the result */
  if (!stackPushResult(VAL_BOOL, bFound))
  {
    ASSERT_TEXT(false,"SCRIPT : Cannot push result for scrTestStructureModule");
    return (false);
  }

  return (true);
}

bool scrForceDamage(void)
{
  DROID* psDroid;
  STRUCTURE* psStructure;
  FEATURE* psFeature;
  BASE_OBJECT* psObj;
  uint32_t damagePercent;
  uint32_t newVal;

  /* OK - let's get the vars */
  if (!stackPopParams(2, ST_BASEOBJECT, &psObj, VAL_INT, &damagePercent))
  {
    ASSERT_TEXT(false,"Cannot pop params for scrForceDamage");
    return (false);
  }

  /* Got to be a percent, so must be less than or equal to 100 */
  if (damagePercent > 100)
  {
    ASSERT_TEXT(false,"scrForceDamage : You're supposed to be passing in a PERCENTAGE VALUE, \
			instead I got given %d, which is clearly no good, now is it!?");
    return (false);
  }

  /* Get percentage in range [0.1] */
  FRACT divisor = MAKEFRACT(damagePercent) / 100;

  /* See what we're dealing with */
  switch (psObj->type)
  {
    case OBJ_DROID:
      psDroid = (DROID*)psObj;
      newVal = MAKEINT((divisor * psDroid->originalBody));
      psDroid->body = newVal;
      break;
    case OBJ_STRUCTURE:
      psStructure = (STRUCTURE*)psObj;
      newVal = MAKEINT((divisor * structureBody(psStructure)));
      psStructure->body = static_cast<uint16_t>(newVal);
      break;
    case OBJ_FEATURE:
      psFeature = (FEATURE*)psObj;
    /* Some features cannot be damaged */
      if (psFeature->psStats->damageable)
      {
        newVal = MAKEINT((divisor * psFeature->psStats->body));
        psFeature->body = newVal;
      }
      break;
    default: ASSERT_TEXT(false,"Unsupported base object type in scrForceDamage");
      return (false);
      break;
  }

  return (true);
}

// Kills of a droid without spawning any explosion effects.

bool scrDestroyUnitsInArea(void)
{
  int32_t x1, y1, x2, y2;
  uint32_t player;
  uint32_t count = 0;

  if (!stackPopParams(5, VAL_INT, &x1, VAL_INT, &y1, VAL_INT, &x2, VAL_INT, &y2, VAL_INT, &player))
  {
    ASSERT_TEXT(false,"Cannot get params for scrDestroyUnitsInArea");
    return (false);
  }

  if (player >= MAX_PLAYERS)
    ASSERT_TEXT(false,"Invalid player number in scrKillDroidsInArea");

  std::vector<DROID*> droidSnapshot(apsDroidLists[player].begin(), apsDroidLists[player].end());
  for (DROID* psDroid : droidSnapshot)
  {
    if ((psDroid->x > x1) && (psDroid->x < x2) && (psDroid->y > y1) && (psDroid->y < y2))
    {
      /* then it's inside the area */
      destroyDroid(psDroid);
      count++;
    }
  }

  if (!stackPushResult(VAL_INT, count))
    return (false);

  return (true);
}

bool scrRemoveDroid(void)
{
  DROID* psDroid;

  if (!stackPopParams(1, ST_DROID, &psDroid))
  {
    ASSERT_TEXT(false,"Cannot get vars for scrRemoveDroid!");
    return (false);
  }

  if (psDroid)
    vanishDroid(psDroid);

  return (true);
}

bool structHasModule(STRUCTURE* psStruct)
{
  /* Fail if the structure isn't built yet */
  if (psStruct->status != SS_BUILT)
    return (false);

  /* Not found yet */
  bool bFound = false;

  if (psStruct == nullptr)
  {
    ASSERT_TEXT(psStruct!=NULL,"structHasModule - Testing for a module from a NULL struct - huh!?");
    return (false);
  }

  if (psStruct)
  {
    /* Grab a stats pointer */
    STRUCTURE_STATS* psStats = psStruct->pStructureType;
    if (StructIsFactory(psStruct) || psStats->type == REF_POWER_GEN || psStats->type == REF_RESEARCH)
      switch (psStats->type)
      {
        case REF_POWER_GEN:
          if (((POWER_GEN*)psStruct->pFunctionality)->capacity)
            bFound = true;
          break;
        case REF_FACTORY:
        case REF_VTOL_FACTORY:
          if (((FACTORY*)psStruct->pFunctionality)->capacity)
            bFound = true;
          break;
        case REF_RESEARCH:
          if (((RESEARCH_FACILITY*)psStruct->pFunctionality)->capacity)

            bFound = true;
          break;
        default:
          //no other structures can have modules attached
          break;
      }
    else
      /* Wrong type of building - cannot have a module */
      bFound = false;
  }
  return (bFound);
}

// give player a template belonging to another.
bool scrAddTemplate(void)
{
  DROID_TEMPLATE* psTemplate;
  uint32_t player;

  if (!stackPopParams(2, ST_TEMPLATE, &psTemplate, VAL_INT, &player))
    return false;
  if (player >= MAX_PLAYERS)
  {
    Fatal("scrAddTemplate:player number is too high");
    return false;
  }

  
  if (addTemplate(player, psTemplate))
  {
    if (!stackPushResult(VAL_BOOL,true))
      return false;
  }
  else
  {
    if (!stackPushResult(VAL_BOOL,false))
      return false;
  }
  return true;
}

// additional structure check
bool structDoubleCheck(BASE_STATS* psStat, uint32_t xx, uint32_t yy)
{
  uint32_t x;
  uint8_t count = 0;

  auto psBuilding = (STRUCTURE_STATS*)psStat;

  uint32_t xTL = xx - 1;
  uint32_t yTL = yy - 1;
  uint32_t xBR = (xx + psBuilding->baseWidth);
  uint32_t yBR = (yy + psBuilding->baseBreadth);
  // can you get past it?

  uint32_t y = yTL;	// top
  for (x = xTL; x != xBR + 1; x++)
    if (fpathGroundBlockingTile(x, y))
    {
      count++;
      break;
    }

  y = yBR;	// bottom
  for (x = xTL; x != xBR + 1; x++)
    if (fpathGroundBlockingTile(x, y))
    {
      count++;
      break;
    }

  x = xTL;	// left
  for (y = yTL + 1; y != yBR; y++)
    if (fpathGroundBlockingTile(x, y))
    {
      count++;
      break;
    }

  x = xBR;	// right
  for (y = yTL + 1; y != yBR; y++)
    if (fpathGroundBlockingTile(x, y))
    {
      count++;
      break;
    }

  if (count < 2)//no more than one blocking side.
    return true;
  return false;
}

// pick a structure location(only used in skirmish game at 27Aug) ajl.
bool scrPickStructLocation(void)
{
  int32_t* pX,* pY;
  int32_t index;
  uint32_t numIterations = 30;
  bool found = false;
  uint32_t incX, incY;
  int32_t x = 0, y = 0;
  uint32_t player;

  if (!stackPopParams(4, ST_STRUCTURESTAT, &index, VAL_REF | VAL_INT, &pX, VAL_REF | VAL_INT, &pY, VAL_INT, &player))
    return false;

  if (player >= MAX_PLAYERS)
  {
    Fatal("scrPickStructLocation:player number is too high");
    return false;
  }

  // check for wacky coords.
  if (*pX < 0 || *pX > static_cast<int32_t>(mapWidth << TILE_SHIFT) || *pY < 0 || *pY > static_cast<int32_t>(mapHeight << TILE_SHIFT))
    goto failedstructloc;

  STRUCTURE_STATS* psStat = &asStructureStats[index];			// get stat.
  uint32_t startX = *pX >> TILE_SHIFT;					// change to tile coords.
  uint32_t startY = *pY >> TILE_SHIFT;

  for (incX = 1, incY = 1; incX < numIterations; incX++, incY++)
  {
    if (!found)
    {			//top
      y = startY - incY;
      for (x = startX - incX; x < static_cast<int32_t>(startX + incX); x++)
        if (validLocation((BASE_STATS*)psStat, x, y, player, false) && structDoubleCheck((BASE_STATS*)psStat, x, y))
        {
          found = true;
          break;
        }
    }

    if (!found)
    {			//right
      x = startX + incX;
      for (y = startY - incY; y < static_cast<int32_t>(startY + incY); y++)
        if (validLocation((BASE_STATS*)psStat, x, y, player, false) && structDoubleCheck((BASE_STATS*)psStat, x, y))
        {
          found = true;
          break;
        }
    }

    if (!found)
    {			//bot
      y = startY + incY;
      for (x = startX + incX; x > static_cast<int32_t>(startX - incX); x--)
        if (validLocation((BASE_STATS*)psStat, x, y, player, false) && structDoubleCheck((BASE_STATS*)psStat, x, y))
        {
          found = true;
          break;
        }
    }

    if (!found)
    {			//left
      x = startX - incX;
      for (y = startY + incY; y > static_cast<int32_t>(startY - incY); y--)
        if (validLocation((BASE_STATS*)psStat, x, y, player, false) && structDoubleCheck((BASE_STATS*)psStat, x, y))
        {
          found = true;
          break;
        }
    }

    if (found)
      break;
  }

  if (found)	// did It!
  {
    // back to world coords.
    *pX = (x << TILE_SHIFT) + (psStat->baseWidth * (TILE_UNITS / 2));
    *pY = (y << TILE_SHIFT) + (psStat->baseBreadth * (TILE_UNITS / 2));

    if (!stackPushResult(VAL_BOOL, true))		// success!
      return false;

    return true;
  }
failedstructloc: if (!stackPushResult(VAL_BOOL,false))		// failed!
    return false;
  return true;
}

// Sets the transporter entry and exit points for the map
bool scrSetTransporterExit(void)
{
  int32_t iPlayer, iExitTileX, iExitTileY;

  if (!stackPopParams(3, VAL_INT, &iPlayer, VAL_INT, &iExitTileX, VAL_INT, &iExitTileY))
    return false;

  missionSetTransporterExit(iPlayer, iExitTileX, iExitTileY);

  return true;
}

// Fly transporters in at start of map
bool scrFlyTransporterIn(void)
{
  int32_t iPlayer, iEntryTileX, iEntryTileY;
  int32_t bTrackTransporter;

  if (!stackPopParams(4, VAL_INT, &iPlayer, VAL_INT, &iEntryTileX, VAL_INT, &iEntryTileY, VAL_BOOL, &bTrackTransporter))
    return false;

  missionSetTransporterEntry(iPlayer, iEntryTileX, iEntryTileY);
  missionFlyTransportersIn(iPlayer, bTrackTransporter);

  return true;
}

/*
 ** scrGetGameStatus
 *
 *  FILENAME: C:\Deliverance\SrcPSX\ScriptFuncs.c
 *
 *  PARAMETERS: The parameter passed must be one of the STATUS_ variable 
 *
 *  DESCRIPTION: Returns various BOOL options in the game	e.g. If the reticule is open 
 *      - You should use the externed variable intMode for other game mode options 
 *        e.g. in the intelligence screen or desgin screen)
 *
 *  RETURNS:
 *
 */
bool scrGetGameStatus(void)
{
  int32_t GameChoice;

  if (!stackPopParams(1, VAL_INT, &GameChoice))
    return false;

  //	DBPRINTF(("getgamestatus choice=%d\n",GameChoice));

  bool result = false;		// the default result is false

  switch (GameChoice)
  {
    case STATUS_ReticuleIsOpen:
      if (widgGetFromID(psWScreen,IDRET_FORM) != nullptr)
        result = true;
      break;

    case STATUS_BattleMapViewEnabled:
      //			if (driveTacticalActive()==TRUE) result=TRUE;

      if (result == true)
        DebugTrace("battle map active");
      else
        DebugTrace("battle map notactive");

      break;
    case STATUS_DeliveryReposInProgress:
      if (DeliveryReposValid() == true)
        result = true;
      break;

    default: ASSERT_TEXT(false,"ScrGetGameStatus. Invalid STATUS_ variable");
      break;
  }

  if (!stackPushResult(VAL_BOOL, result))
    return false;
  return true;
}

//get the colour number used by a player
bool scrGetPlayerColour(void)
{
  int32_t player;

  if (!stackPopParams(1, VAL_INT, &player))
    return false;

  if (player >= MAX_PLAYERS)
  {
    Fatal("scrGetPlayerColour:player number is too high");
    return false;
  }

  int32_t colour = getPlayerColour(player);

  if (!stackPushResult(VAL_INT, colour))
    return false;

  return true;
}

//set the colour number to use for a player
bool scrSetPlayerColour(void)
{
  int32_t player, colour;

  if (!stackPopParams(2, VAL_INT, &colour, VAL_INT, &player))
    return false;

  if (player >= MAX_PLAYERS)
  {
    Fatal("scrSetPlayerColour:player number is too high");
    return false;
  }

  if (colour >= MAX_PLAYERS)
  {
    Fatal("scrSetPlayerColour:colour number is too high");
    return false;
  }

  //not the end of the world if this doesn't work so don't check the return code
  (void)setPlayerColour(player, colour);

  return true;
}

//set all droids in an area to belong to a different player - returns the number of droids changed
bool scrTakeOverDroidsInArea(void)
{
  int32_t fromPlayer, toPlayer, x1, x2, y1, y2;

  if (!stackPopParams(6, VAL_INT, &fromPlayer, VAL_INT, &toPlayer, VAL_INT, &x1, VAL_INT, &y1, VAL_INT, &x2, VAL_INT, &y2))
    return false;

  if (fromPlayer >= MAX_PLAYERS || toPlayer >= MAX_PLAYERS)
  {
    Fatal("scrTakeOverUnitsInArea:player number is too high");
    return false;
  }

  if (x1 > MAP_MAXWIDTH << TILE_SHIFT)
  {
    Fatal("scrTakeOverUnitsInArea: x1 is greater than max mapWidth");
    return false;
  }

  if (x2 > MAP_MAXWIDTH << TILE_SHIFT)
  {
    Fatal("scrTakeOverUnitsInArea: x2 is greater than max mapWidth");
    return false;
  }

  if (y1 > MAP_MAXHEIGHT << TILE_SHIFT)
  {
    Fatal("scrTakeOverUnitsInArea: y1 is greater than max mapHeight");
    return false;
  }

  if (y2 > MAP_MAXHEIGHT << TILE_SHIFT)
  {
    Fatal("scrTakeOverUnitsInArea: y2 is greater than max mapHeight");
    return false;
  }

  int32_t numChanged = 0;
  std::vector<DROID*> droidSnapshot(apsDroidLists[fromPlayer].begin(), apsDroidLists[fromPlayer].end());
  for (DROID* psDroid : droidSnapshot)
  {
    //check if within area specified
    if (psDroid->x >= x1 && psDroid->x <= x2 && psDroid->y >= y1 && psDroid->y <= y2)
      //give the droid away
      if (giftSingleDroid(psDroid, toPlayer))
        numChanged++;
  }

  if (!stackPushResult(VAL_INT, numChanged))
    return false;

  return true;
}

/*this takes over a single droid and passes a pointer back to the new one*/
bool scrTakeOverSingleDroid(void)
{
  int32_t playerToGain;
  DROID* psDroidToTake;

  if (!stackPopParams(2, ST_DROID, &psDroidToTake, VAL_INT, &playerToGain))
    return false;

  if (playerToGain >= MAX_PLAYERS)
  {
    Fatal("scrTakeOverSingleUnit:player number is too high");
    return false;
  }

  if (psDroidToTake == nullptr)
  {
    Fatal("scrTakeOverSingleUnit: Null unit");
    return false;
  }

  
  DROID* psNewDroid = giftSingleDroid(psDroidToTake, playerToGain);

  if (!stackPushResult(static_cast<INTERP_TYPE>(ST_DROID), (int32_t)psNewDroid))
    return false;
  return true;
}

// set all droids in an area of a certain experience level or less to belong to
// a different player - returns the number of droids changed
bool scrTakeOverDroidsInAreaExp(void)
{
  int32_t fromPlayer, toPlayer, x1, x2, y1, y2, level, maxUnits;

  if (!stackPopParams(8, VAL_INT, &fromPlayer, VAL_INT, &toPlayer, VAL_INT, &x1, VAL_INT, &y1, VAL_INT, &x2, VAL_INT, &y2, VAL_INT, &level, VAL_INT,
                      &maxUnits))
    return false;

  if (fromPlayer >= MAX_PLAYERS || toPlayer >= MAX_PLAYERS)
  {
    Fatal("scrTakeOverUnitsInArea:player number is too high");
    return false;
  }

  if (x1 > MAP_MAXWIDTH << TILE_SHIFT)
  {
    Fatal("scrTakeOverUnitsInArea: x1 is greater than max mapWidth");
    return false;
  }

  if (x2 > MAP_MAXWIDTH << TILE_SHIFT)
  {
    Fatal("scrTakeOverUnitsInArea: x2 is greater than max mapWidth");
    return false;
  }

  if (y1 > MAP_MAXHEIGHT << TILE_SHIFT)
  {
    Fatal("scrTakeOverUnitsInArea: y1 is greater than max mapHeight");
    return false;
  }

  if (y2 > MAP_MAXHEIGHT << TILE_SHIFT)
  {
    Fatal("scrTakeOverUnitsInArea: y2 is greater than max mapHeight");
    return false;
  }

  int32_t numChanged = 0;
  std::vector<DROID*> droidSnapshot(apsDroidLists[fromPlayer].begin(), apsDroidLists[fromPlayer].end());
  for (DROID* psDroid : droidSnapshot)
  {
    //check if within area specified
    if ((psDroid->droidType != DROID_CONSTRUCT) && (psDroid->droidType != DROID_REPAIR) && (psDroid->droidType != DROID_CYBORG_CONSTRUCT) && (psDroid
        ->droidType != DROID_CYBORG_REPAIR) &&
      //			((SDWORD)getDroidLevel(psDroid) <= level) &&
      (static_cast<int32_t>(psDroid->numKills) <= level) && psDroid->x >= x1 && psDroid->x <= x2 && psDroid->y >= y1 && psDroid->y <= y2)
      //give the droid away
      if (giftSingleDroid(psDroid, toPlayer))
        numChanged++;

    if (numChanged >= maxUnits)
      break;
  }

  if (!stackPushResult(VAL_INT, numChanged))
    return false;

  return true;
}

/*this takes over a single structure and passes a pointer back to the new one*/
bool scrTakeOverSingleStructure(void)
{
  int32_t playerToGain;
  STRUCTURE* psStructToTake,* psNewStruct;

  if (!stackPopParams(2, ST_STRUCTURE, &psStructToTake, VAL_INT, &playerToGain))
    return false;

  if (playerToGain >= MAX_PLAYERS)
  {
    Fatal("scrTakeOverSingleStructure:player number is too high");
    return false;
  }

  if (psStructToTake == nullptr)
  {
    Fatal("scrTakeOverSingleStructure: Null structure");
    return false;
  }

  
  uint32_t structureInc = psStructToTake->pStructureType->ref - REF_STRUCTURE_START;
  if (playerToGain == static_cast<int32_t>(selectedPlayer) && StructIsFactory(psStructToTake) && asStructLimits[playerToGain][structureInc].
    currentQuantity >= MAX_FACTORY)
  {
    DebugTrace("scrTakeOverSingleStructure - factory ignored for selectedPlayer\n");
    psNewStruct = nullptr;
  }
  else
  {
    psNewStruct = giftSingleStructure(psStructToTake, playerToGain, true);
    if (psNewStruct)
    {
      //check the structure limits aren't compromised
      if (asStructLimits[playerToGain][structureInc].currentQuantity > asStructLimits[playerToGain][structureInc].limit)
        asStructLimits[playerToGain][structureInc].limit = asStructLimits[playerToGain][structureInc].currentQuantity;
      //for each structure taken - add graphical effect if the selectedPlayer
      if (playerToGain == static_cast<int32_t>(selectedPlayer))
        assignSensorTarget((BASE_OBJECT*)psNewStruct);
    }
  }

  if (!stackPushResult(static_cast<INTERP_TYPE>(ST_STRUCTURE), (int32_t)psNewStruct))
    return false;
  return true;
}

//set all structures in an area to belong to a different player - returns the number of droids changed
//will not work on factories for the selectedPlayer
bool scrTakeOverStructsInArea(void)
{
  int32_t fromPlayer, toPlayer, x1, x2, y1, y2;

  if (!stackPopParams(6, VAL_INT, &fromPlayer, VAL_INT, &toPlayer, VAL_INT, &x1, VAL_INT, &y1, VAL_INT, &x2, VAL_INT, &y2))
    return false;

  if (fromPlayer >= MAX_PLAYERS || toPlayer >= MAX_PLAYERS)
  {
    Fatal("scrTakeOverStructsInArea:player number is too high");
    return false;
  }

  if (x1 > MAP_MAXWIDTH << TILE_SHIFT)
  {
    Fatal("scrTakeOverStructsInArea: x1 is greater than max mapWidth");
    return false;
  }

  if (x2 > MAP_MAXWIDTH << TILE_SHIFT)
  {
    Fatal("scrTakeOverStructsInArea: x2 is greater than max mapWidth");
    return false;
  }

  if (y1 > MAP_MAXHEIGHT << TILE_SHIFT)
  {
    Fatal("scrTakeOverStructsInArea: y1 is greater than max mapHeight");
    return false;
  }

  if (y2 > MAP_MAXHEIGHT << TILE_SHIFT)
  {
    Fatal("scrTakeOverStructsInArea: y2 is greater than max mapHeight");
    return false;
  }

  int32_t numChanged = 0;
  std::vector<STRUCTURE*> structSnapshot(apsStructLists[fromPlayer].begin(), apsStructLists[fromPlayer].end());
  for (STRUCTURE* psStruct : structSnapshot)
  {
    //check if within area specified
    if (psStruct->x >= x1 && psStruct->x <= x2 && psStruct->y >= y1 && psStruct->y <= y2)
    {
      //changed this so allows takeOver is have less than 5 factories
      //don't work on factories for the selectedPlayer
      uint32_t structureInc = psStruct->pStructureType->ref - REF_STRUCTURE_START;
      if (toPlayer == static_cast<int32_t>(selectedPlayer) && StructIsFactory(psStruct) && asStructLimits[toPlayer][structureInc].currentQuantity >=
        MAX_FACTORY)
        DebugTrace("scrTakeOverStructsInArea - factory ignored for selectedPlayer\n");
      else
      {
        //give the structure away
        STRUCTURE* psNewStruct = giftSingleStructure(psStruct, toPlayer, true);
        if (psNewStruct)
        {
          numChanged++;
          //check the structure limits aren't compromised
          //structureInc = psNewStruct->pStructureType->ref - REF_STRUCTURE_START;
          if (asStructLimits[toPlayer][structureInc].currentQuantity > asStructLimits[toPlayer][structureInc].limit)
            asStructLimits[toPlayer][structureInc].limit = asStructLimits[toPlayer][structureInc].currentQuantity;
          //for each structure taken - add graphical effect if the selectedPlayer
          if (toPlayer == static_cast<int32_t>(selectedPlayer))
            assignSensorTarget((BASE_OBJECT*)psNewStruct);
        }
      }
    }
  }

  if (!stackPushResult(VAL_INT, numChanged))
    return false;

  return true;
}

//set Flag for defining what happens to the droids in a Transporter
bool scrSetDroidsToSafetyFlag(void)
{
  int32_t bState;

  if (!stackPopParams(1, VAL_BOOL, &bState))
    return false;

  setDroidsToSafetyFlag(bState);

  return true;
}

//set Flag for defining whether the coded countDown is called
bool scrSetPlayCountDown(void)
{
  int32_t bState;

  if (!stackPopParams(1, VAL_BOOL, &bState))
    return false;

  setPlayCountDown(bState);

  return true;
}

//get the number of droids currently onthe map for a player
bool scrGetDroidCount(void)
{
  int32_t player;

  if (!stackPopParams(1, VAL_INT, &player))
    return false;

  if (player >= MAX_PLAYERS)
  {
    Fatal("scrGetUnitCount:player number is too high");
    return false;
  }

  if (!stackPushResult(VAL_INT, getNumDroids(player)))
    return false;

  return true;
}

// fire a weapon stat at an object
bool scrFireWeaponAtObj(void)
{
  int32_t wIndex;
  BASE_OBJECT* psTarget;
  WEAPON sWeapon;

  if (!stackPopParams(2, ST_WEAPON, &wIndex, ST_BASEOBJECT, &psTarget))
    return false;

  if (psTarget == nullptr)
  {
    ASSERT_TEXT(false,"scrFireWeaponAtObj: Null target pointer");
    return false;
  }

  memset(&sWeapon, 0, sizeof(WEAPON));
  sWeapon.nStat = wIndex;

  // send the projectile using the selectedPlayer so that it can always be seen
  proj_SendProjectile(&sWeapon, nullptr, selectedPlayer, psTarget->x, psTarget->y, psTarget->z, psTarget, true);

  return true;
}

// fire a weapon stat at a location
bool scrFireWeaponAtLoc(void)
{
  int32_t wIndex, x, y;
  WEAPON sWeapon;

  if (!stackPopParams(3, ST_WEAPON, &wIndex, VAL_INT, &x, VAL_INT, &y))
    return false;

  memset(&sWeapon, 0, sizeof(WEAPON));
  sWeapon.nStat = wIndex;

  // send the projectile using the selectedPlayer so that it can always be seen
  proj_SendProjectile(&sWeapon, nullptr, selectedPlayer, x, y, map_Height(x, y), nullptr, true);

  return true;
}

// set the number of kills for a droid
bool scrSetDroidKills(void)
{
  DROID* psDroid;
  int32_t kills;

  if (!stackPopParams(2, ST_DROID, &psDroid, VAL_INT, &kills))
    return true;

  if ((psDroid == nullptr) || (psDroid->type != OBJ_DROID))
  {
    Fatal("scrSetUnitKills: NULL/invalid unit pointer");
    return false;
  }

  psDroid->numKills = static_cast<uint16_t>(kills);

  return true;
}

// reset the visibility for a player
bool scrResetPlayerVisibility(void)
{
  int32_t player;

  if (!stackPopParams(1, VAL_INT, &player))
    return false;

  if (player < 0 || player > MAX_PLAYERS)
  {
    Fatal("scrResetPlayerVisibility: invalid player");
    return false;
  }

  for (int32_t i = 0; i < MAX_PLAYERS; i++)
  {
    if (i == player)
      continue;

    for (DROID* psObj : apsDroidLists[i])
      psObj->visible[player] = 0;

    for (STRUCTURE* psObj : apsStructLists[i])
      psObj->visible[player] = 0;
  }

  for (FEATURE* psObj : apsFeatureLists[0])
    psObj->visible[player] = 0;

  clustResetVisibility(player);

  return true;
}

// set the vtol return pos for a player
bool scrSetVTOLReturnPos(void)
{
  int32_t player, tx, ty;

  if (!stackPopParams(3, VAL_INT, &player, VAL_INT, &tx, VAL_INT, &ty))
    return false;

  if (player < 0 || player >= MAX_PLAYERS)
  {
    Fatal("scrSetVTOLReturnPos: invalid player");
    return false;
  }

  asVTOLReturnPos[player].x = (tx * TILE_UNITS) + TILE_UNITS / 2;
  asVTOLReturnPos[player].y = (ty * TILE_UNITS) + TILE_UNITS / 2;

  return true;
}

//called via the script in a Limbo Expand level to set the level to plain ol' expand
bool scrResetLimboMission(void)
{
  //check currently on a Limbo expand mission
  if (!missionLimboExpand())
  {
    Fatal("scrResetLimboMission: current mission type invalid");
    return false;
  }

  //turn it into an expand mission
  resetLimboMission();

  return true;
}

// skirmish only.
bool scrIsVtol(void)
{
  DROID* psDroid;

  if (!stackPopParams(1, ST_DROID, &psDroid))
    return true;

  if (psDroid == nullptr)
    ASSERT_TEXT(false,"scrIsVtol: null droid passed in.");

  bool result = vtolDroid(psDroid);
  if (!stackPushResult(VAL_BOOL, result))
    return false;
  return true;
}


// do the setting up of the template list for the tutorial.
bool scrTutorialTemplates(void)
{
  DROID_TEMPLATE* psCurr,* psPrev;
  char pName[MAX_NAME_SIZE];

  // find ViperLtMGWheels
  strcpy(pName, "ViperLtMGWheels");
  if (!getResourceName(pName))
  {
    Fatal("tutorial template setup failed");
    return false;
  }

  getDroidResourceName(pName);

  for (psCurr = apsDroidTemplates[selectedPlayer], psPrev = nullptr; psCurr != nullptr; psCurr = psCurr->psNext)
  {
    if (strcmp(pName, psCurr->aName) == 0)
    {
      if (psPrev)
        psPrev->psNext = psCurr->psNext;
      else
        apsDroidTemplates[selectedPlayer] = psCurr->psNext;
      //quit looking cos found
      break;
    }
    psPrev = psCurr;
  }

  // Delete the template.
  if (psCurr)
    delete psCurr;
  else
  {
    Fatal("tutorial template setup failed");
    return false;
  }
  return true;
}
