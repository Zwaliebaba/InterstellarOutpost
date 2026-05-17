#include "pch.h"
#include <vector>
#include "ScriptAI.h"
#include "Cluster.h"
#include "CmdDroid.h"
#include "Geometry.h"
#include "Group.h"
#include "Map.h"
#include "NetPlayStub.h"
#include "Objects.h"
#include "Order.h"
#include "Projectile.h"
#include "Script.h"
#include "ScriptTabs.h"
#include "gateway.h"
#include "multiplay.h"
#include "power.h"
#include "research.h"

// Add a droid to a group
bool scrGroupAddDroid(void)
{
  DROID_GROUP* psGroup;
  DROID* psDroid;

  if (!stackPopParams(2, ST_GROUP, &psGroup, ST_DROID, &psDroid))
    return false;

  if (psDroid == nullptr)
    return false;
  if (psDroid->droidType == DROID_COMMAND)
  {
    Fatal("scrGroupAdd: cannot add a command droid to a group");
    return false;
  }
  if (psDroid->droidType == DROID_TRANSPORTER)
  {
    Fatal("scrGroupAdd: cannot add a transporter to a group");
    return false;
  }

  grpJoin(psGroup, psDroid);

  return true;
}

// Add droids in an area to a group
bool scrGroupAddArea(void)
{
  DROID_GROUP* psGroup;
  int32_t x1, y1, x2, y2, player;

  if (!stackPopParams(6, ST_GROUP, &psGroup, VAL_INT, &player, VAL_INT, &x1, VAL_INT, &y1, VAL_INT, &x2, VAL_INT, &y2))
    return false;

  if (player < 0 || player >= MAX_PLAYERS)
  {
    Fatal("scrGroupAddArea: invalid player");
    return false;
  }

  DBP0(("groupAddArea: player %d (%d,%d) -> (%d,%d)\n", player, x1,y1,x2,y2));

  for (DROID* psDroid : apsDroidLists[player])
  {
    if (static_cast<int32_t>(psDroid->x) >= x1 && static_cast<int32_t>(psDroid->x) <= x2 && static_cast<int32_t>(psDroid->y) >=
      y1 && static_cast<int32_t>(psDroid->y) <= y2 && psDroid->droidType != DROID_COMMAND && psDroid->droidType !=
      DROID_TRANSPORTER)

      grpJoin(psGroup, psDroid);
  }

  return true;
}

// Add groupless droids in an area to a group
bool scrGroupAddAreaNoGroup(void)
{
  DROID_GROUP* psGroup;
  int32_t x1, y1, x2, y2, player;

  if (!stackPopParams(6, ST_GROUP, &psGroup, VAL_INT, &player, VAL_INT, &x1, VAL_INT, &y1, VAL_INT, &x2, VAL_INT, &y2))
    return false;

  if (player < 0 || player >= MAX_PLAYERS)
  {
    Fatal("scrGroupAddAreaNoGroup: invalid player");
    return false;
  }

  for (DROID* psDroid : apsDroidLists[player])
  {
    if (static_cast<int32_t>(psDroid->x) >= x1 && static_cast<int32_t>(psDroid->x) <= x2 && static_cast<int32_t>(psDroid->y) >=
      y1 && static_cast<int32_t>(psDroid->y) <= y2 && psDroid->droidType != DROID_COMMAND && psDroid->droidType !=
      DROID_TRANSPORTER && psDroid->psGroup == nullptr)
      grpJoin(psGroup, psDroid);
  }

  return true;
}

// Move the droids from one group to another
bool scrGroupAddGroup(void)
{
  DROID_GROUP *psTo, *psFrom;
  DROID* psNext;

  if (!stackPopParams(2, ST_GROUP, &psTo, ST_GROUP, &psFrom))
    return false;

  for (DROID* psDroid = psFrom->psList; psDroid; psDroid = psNext)
  {
    psNext = psDroid->psGrpNext;
    grpJoin(psTo, psDroid);
  }

  return true;
}

// check if a droid is a member of a group
bool scrGroupMember(void)
{
  DROID_GROUP* psGroup;
  DROID* psDroid;
  bool retval;

  if (!stackPopParams(2, ST_GROUP, &psGroup, ST_DROID, &psDroid))
    return false;

  if (psDroid == nullptr)
    return false;

  if (psDroid->psGroup == psGroup)
    retval = true;
  else
    retval = false;

  if (!stackPushResult(VAL_BOOL, retval))
    return false;

  return true;
}

// returns number of idle droids in a group.
bool scrIdleGroup(void)
{
  DROID_GROUP* psGroup;
  uint32_t count = 0;

  if (!stackPopParams(1, ST_GROUP, &psGroup))
    return false;

  for (DROID* psDroid = psGroup->psList; psDroid; psDroid = psDroid->psGrpNext)
  {
    if (psDroid->order == DORDER_NONE || (psDroid->order == DORDER_GUARD && psDroid->psTarget == nullptr))
      count++;
  }

  if (!stackPushResult(VAL_INT, count))
    return false;
  return true;
}

// variables for the group iterator
DROID_GROUP* psScrIterateGroup;
DROID* psScrIterateGroupDroid;

// initialise iterating a groups members
bool scrInitIterateGroup(void)
{
  DROID_GROUP* psGroup;

  if (!stackPopParams(1, ST_GROUP, &psGroup))
    return false;

  psScrIterateGroup = psGroup;
  psScrIterateGroupDroid = psGroup->psList;

  return true;
}

// iterate through a groups members
bool scrIterateGroup(void)
{
  DROID_GROUP* psGroup;
  DROID* psDroid;

  if (!stackPopParams(1, ST_GROUP, &psGroup))
    return false;

  if (psGroup != psScrIterateGroup)
  {
    Fatal("scrIterateGroup: invalid group, InitGroupIterate not called?");
    return false;
  }

  if (psScrIterateGroupDroid != nullptr)
  {
    psDroid = psScrIterateGroupDroid;
    psScrIterateGroupDroid = psScrIterateGroupDroid->psGrpNext;
  }
  else
    psDroid = nullptr;

  if (!stackPushResult(static_cast<INTERP_TYPE>(ST_DROID), (int32_t)psDroid))
    return false;

  return true;
}

// initialise iterating a cluster
bool scrInitIterateCluster(void)
{
  int32_t clusterID;

  if (!stackPopParams(1, VAL_INT, &clusterID))
    return false;

  clustInitIterate(clusterID);

  return true;
}

// iterate a cluster
bool scrIterateCluster(void)
{
  BASE_OBJECT* psObj = clustIterate();

  if (!stackPushResult(static_cast<INTERP_TYPE>(ST_BASEOBJECT), (int32_t)psObj))
    return false;

  return true;
}

// remove a droid from a group
bool scrDroidLeaveGroup(void)
{
  DROID* psDroid;

  if (!stackPopParams(1, ST_DROID, &psDroid))
    return false;

  if (psDroid->psGroup != nullptr)
    grpLeave(psDroid->psGroup, psDroid);

  return true;
}

// Give a group an order
bool scrOrderGroup(void)
{
  DROID_GROUP* psGroup;
  int32_t order;

  if (!stackPopParams(2, ST_GROUP, &psGroup, VAL_INT, &order))
    return false;

  if (order != DORDER_STOP && order != DORDER_RETREAT && order != DORDER_DESTRUCT && order != DORDER_RTR && order != DORDER_RTB &&
    order != DORDER_RUN)
  {
    Fatal("scrOrderGroup: Invalid order");
    return false;
  }

  DBP1(("scrOrderGroup: group %p (%d) order %d\n", psGroup, grpNumMembers(psGroup), order));
  orderGroup(psGroup, static_cast<DROID_ORDER>(order));

  return true;
}

// Give a group an order to a location
bool scrOrderGroupLoc(void)
{
  DROID_GROUP* psGroup;
  int32_t order, x, y;

  if (!stackPopParams(4, ST_GROUP, &psGroup, VAL_INT, &order, VAL_INT, &x, VAL_INT, &y))
    return false;

  if (order != DORDER_MOVE && order != DORDER_SCOUT)
  {
    Fatal("scrOrderGroupLoc: Invalid order");
    return false;
  }
  if (x < 0 || x > static_cast<int32_t>(mapWidth << TILE_SHIFT) || y < 0 || y > static_cast<int32_t>(mapHeight << TILE_SHIFT))
  {
    Fatal("scrOrderGroupLoc: Invalid location");
    return false;
  }

  DBP1(("scrOrderGroupLoc: group %p (%d) order %d (%d,%d)\n", psGroup, grpNumMembers(psGroup), order, x,y));
  orderGroupLoc(psGroup, static_cast<DROID_ORDER>(order), static_cast<uint32_t>(x), static_cast<uint32_t>(y));

  return true;
}

// Give a group an order to an object
bool scrOrderGroupObj(void)
{
  DROID_GROUP* psGroup;
  int32_t order;
  BASE_OBJECT* psObj;

  if (!stackPopParams(3, ST_GROUP, &psGroup, VAL_INT, &order, ST_BASEOBJECT, &psObj))
    return false;

  if (order != DORDER_ATTACK && order != DORDER_HELPBUILD && order != DORDER_DEMOLISH && order != DORDER_REPAIR && order !=
    DORDER_OBSERVE && order != DORDER_EMBARK && order != DORDER_FIRESUPPORT)
  {
    Fatal("scrOrderGroupObj: Invalid order");
    return false;
  }

  DBP1(("scrOrderGroupObj: group %p (%d) order %d,  obj type %d player %d id %d\n", psGroup, grpNumMembers(psGroup), order, psObj->
    type, psObj->player , psObj->id));
  orderGroupObj(psGroup, static_cast<DROID_ORDER>(order), psObj);

  return true;
}

// Give a droid an order
bool scrOrderDroid(void)
{
  DROID* psDroid;
  int32_t order;

  if (!stackPopParams(2, ST_DROID, &psDroid, VAL_INT, &order))
    return false;

  if (psDroid == nullptr)
    return false;

  if (order != DORDER_STOP && order != DORDER_RETREAT && order != DORDER_DESTRUCT && order != DORDER_RTR && order != DORDER_RTB &&
    order != DORDER_RUN)
  {
    Fatal("scrOrderUnit: Invalid order");
    return false;
  }

  orderDroid(psDroid, static_cast<DROID_ORDER>(order));

  return true;
}

// Give a Droid an order to a location
bool scrOrderDroidLoc(void)
{
  DROID* psDroid;
  int32_t order, x, y;

  if (!stackPopParams(4, ST_DROID, &psDroid, VAL_INT, &order, VAL_INT, &x, VAL_INT, &y))
    return false;

  if (psDroid == nullptr)
    return false;

  if (order != DORDER_MOVE && order != DORDER_SCOUT)
  {
    Fatal("scrOrderUnitLoc: Invalid order");
    return false;
  }
  if (x < 0 || x > static_cast<int32_t>(mapWidth << TILE_SHIFT) || y < 0 || y > static_cast<int32_t>(mapHeight << TILE_SHIFT))
  {
    Fatal("scrOrderUnitLoc: Invalid location");
    return false;
  }

  orderDroidLoc(psDroid, static_cast<DROID_ORDER>(order), static_cast<uint32_t>(x), static_cast<uint32_t>(y));

  return true;
}

// Give a Droid an order to an object
bool scrOrderDroidObj(void)
{
  DROID* psDroid;
  int32_t order;
  BASE_OBJECT* psObj;

  if (!stackPopParams(3, ST_DROID, &psDroid, VAL_INT, &order, ST_BASEOBJECT, &psObj))
    return false;

  if (psDroid == nullptr || psObj == nullptr)
    return false;

  if (order != DORDER_ATTACK && order != DORDER_HELPBUILD && order != DORDER_DEMOLISH && order != DORDER_REPAIR && order !=
    DORDER_OBSERVE && order != DORDER_EMBARK && order != DORDER_FIRESUPPORT)
  {
    Fatal("scrOrderUnitObj: Invalid order");
    return false;
  }

  orderDroidObj(psDroid, static_cast<DROID_ORDER>(order), psObj);

  return true;
}

// Give a Droid an order with a stat
bool scrOrderDroidStatsLoc(void)
{
  DROID* psDroid;
  int32_t order, x, y, statIndex;

  if (!stackPopParams(5, ST_DROID, &psDroid, VAL_INT, &order, ST_STRUCTURESTAT, &statIndex, VAL_INT, &x, VAL_INT, &y))
    return false;

  if (statIndex < 0 || statIndex >= static_cast<int32_t>(numStructureStats))
  {
    Fatal("scrOrderUnitStatsLoc: invalid structure stat");
    return false;
  }
  auto psStats = (BASE_STATS*)(asStructureStats + statIndex);

  if (psDroid == nullptr)
    return false;

  if (x < 0 || x > static_cast<int32_t>(mapWidth) * TILE_UNITS || y < 0 || y > static_cast<int32_t>(mapHeight) * TILE_UNITS)
  {
    Fatal("scrOrderUnitStatsLoc: Invalid location");
    return false;
  }

  if (order != DORDER_BUILD)
  {
    Fatal("scrOrderUnitStatsLoc: Invalid order");
    return false;
  }

  // Don't allow scripts to order structure builds if players structure
  // limit has been reached.
  if (IsPlayerStructureLimitReached(psDroid->player) == false)
    orderDroidStatsLoc(psDroid, static_cast<DROID_ORDER>(order), psStats, static_cast<uint32_t>(x), static_cast<uint32_t>(y));
  //#ifdef PSX
  //	else {
  //		BeepMessage(STR_GAM_MAXSTRUCTSREACHED);
  //#endif
  //	}

  return true;
}

// set the secondary state for a droid
bool scrSetDroidSecondary(void)
{
  DROID* psDroid;
  int32_t sec, state;

  if (!stackPopParams(3, ST_DROID, &psDroid, VAL_INT, &sec, VAL_INT, &state))
    return false;

  if (psDroid == nullptr)
    return false;

  secondarySetState(psDroid, static_cast<SECONDARY_ORDER>(sec), static_cast<SECONDARY_STATE>(state));

  return true;
}

// set the secondary state for a droid
bool scrSetGroupSecondary(void)
{
  DROID_GROUP* psGroup;
  int32_t sec, state;

  if (!stackPopParams(3, ST_GROUP, &psGroup, VAL_INT, &sec, VAL_INT, &state))
    return false;

  grpSetSecondary(psGroup, static_cast<SECONDARY_ORDER>(sec), static_cast<SECONDARY_STATE>(state));

  return true;
}

// add a droid to a commander
bool scrCmdDroidAddDroid(void)
{
  DROID *psDroid, *psCommander;

  if (!stackPopParams(2, ST_DROID, &psCommander, ST_DROID, &psDroid))
    return false;

  cmdDroidAddDroid(psCommander, psDroid);

  return true;
}

// store the prefered and ignore targets for the target functions
uint32_t scrStructPref, scrStructIgnore;
uint32_t scrDroidPref, scrDroidIgnore;

// reset the structure preferences
bool scrResetStructTargets(void)
{
  scrStructPref = 0;
  scrStructIgnore = 0;

  return true;
}

// reset the droid preferences
bool scrResetDroidTargets(void)
{
  scrDroidPref = 0;
  scrDroidIgnore = 0;

  return true;
}

// set prefered structure target types
bool scrSetStructTarPref(void)
{
  uint32_t pref;

  if (!stackPopParams(1, VAL_INT, &pref))
    return false;

  ASSERT_TEXT(
    SCR_ST_HQ == pref || SCR_ST_FACTORY == pref || SCR_ST_POWER_GEN == pref || SCR_ST_RESOURCE_EXTRACTOR == pref || SCR_ST_WALL == pref || SCR_ST_RESEARCH == pref || SCR_ST_REPAIR_FACILITY == pref || SCR_ST_COMMAND_CONTROL == pref || SCR_ST_CYBORG_FACTORY == pref || SCR_ST_VTOL_FACTORY == pref || SCR_ST_REARM_PAD == pref || SCR_ST_SENSOR == pref || SCR_ST_DEF_GROUND == pref || SCR_ST_DEF_AIR == pref || SCR_ST_DEF_IDF == pref || SCR_ST_DEF_ALL == pref,
    "scrSetStructTarPref: unknown target preference");

  scrStructPref |= pref;

  return true;
}

// set structure target ignore types
bool scrSetStructTarIgnore(void)
{
  uint32_t pref;

  if (!stackPopParams(1, VAL_INT, &pref))
    return false;

  ASSERT_TEXT(
    SCR_ST_HQ == pref || SCR_ST_FACTORY == pref || SCR_ST_POWER_GEN == pref || SCR_ST_RESOURCE_EXTRACTOR == pref || SCR_ST_WALL == pref || SCR_ST_RESEARCH == pref || SCR_ST_REPAIR_FACILITY == pref || SCR_ST_COMMAND_CONTROL == pref || SCR_ST_CYBORG_FACTORY == pref || SCR_ST_VTOL_FACTORY == pref || SCR_ST_REARM_PAD == pref || SCR_ST_SENSOR == pref || SCR_ST_DEF_GROUND == pref || SCR_ST_DEF_AIR == pref || SCR_ST_DEF_IDF == pref || SCR_ST_DEF_ALL == pref,
    "scrSetStructTarIgnore: unknown ignore target");

  scrStructIgnore |= pref;

  return true;
}

// set prefered droid target types
bool scrSetDroidTarPref(void)
{
  uint32_t pref;

  if (!stackPopParams(1, VAL_INT, &pref))
    return false;

  ASSERT_TEXT(
    SCR_DT_COMMAND == pref || SCR_DT_SENSOR == pref || SCR_DT_CONSTRUCT == pref || SCR_DT_REPAIR == pref || SCR_DT_WEAP_GROUND == pref || SCR_DT_WEAP_AIR == pref || SCR_DT_WEAP_IDF == pref || SCR_DT_WEAP_ALL == pref || SCR_DT_LIGHT == pref || SCR_DT_MEDIUM == pref || SCR_DT_HEAVY == pref || SCR_DT_SUPER_HEAVY == pref || SCR_DT_TRACK ==
      pref || SCR_DT_HTRACK == pref || SCR_DT_WHEEL == pref || SCR_DT_LEGS == pref || SCR_DT_GROUND == pref || SCR_DT_VTOL == pref || SCR_DT_HOVER == pref, "scrSetUnitTarPref: unknown target preference");

  scrDroidPref |= pref;

  return true;
}

// set droid target ignore types
bool scrSetDroidTarIgnore(void)
{
  uint32_t pref;

  if (!stackPopParams(1, VAL_INT, &pref))
    return false;

  ASSERT_TEXT(
    SCR_DT_COMMAND == pref || SCR_DT_SENSOR == pref || SCR_DT_CONSTRUCT == pref || SCR_DT_REPAIR == pref || SCR_DT_WEAP_GROUND == pref || SCR_DT_WEAP_AIR == pref || SCR_DT_WEAP_IDF == pref || SCR_DT_WEAP_ALL == pref || SCR_DT_LIGHT == pref || SCR_DT_MEDIUM == pref || SCR_DT_HEAVY == pref || SCR_DT_SUPER_HEAVY == pref || SCR_DT_TRACK ==
      pref || SCR_DT_HTRACK == pref || SCR_DT_WHEEL == pref || SCR_DT_LEGS == pref || SCR_DT_GROUND == pref || SCR_DT_VTOL == pref || SCR_DT_HOVER == pref, "scrSetUnitTarIgnore: unknown ignore target");

  scrDroidIgnore |= pref;

  return true;
}

// get the correct type mask for a structure target
uint32_t scrStructTargetMask(STRUCTURE* psStruct)
{
  uint32_t mask = 0;

  STRUCTURE_STATS* psStats = psStruct->pStructureType;
  switch (psStats->type)
  {
    case REF_HQ:
      mask = SCR_ST_HQ;
      break;
    case REF_FACTORY:
    case REF_FACTORY_MODULE:
      mask = SCR_ST_FACTORY;
      break;
    case REF_POWER_GEN:
    case REF_POWER_MODULE:
      mask = SCR_ST_POWER_GEN;
      break;
    case REF_RESOURCE_EXTRACTOR:
      mask = SCR_ST_RESOURCE_EXTRACTOR;
      break;
    case REF_DEFENSE:
      //if (psStats->numWeaps == 0 && psStats->pSensor != NULL)
      if (psStats->psWeapStat == nullptr && psStats->pSensor != nullptr)
        mask = SCR_ST_SENSOR;
        //else if (psStats->numWeaps > 0)
      else if (psStats->psWeapStat != nullptr)
      {
        //psWStats = psStats->asWeapList[0];
        WEAPON_STATS* psWStats = psStats->psWeapStat;
        if (!proj_Direct(psWStats))
          mask = SCR_ST_DEF_IDF;
        else if (psWStats->surfaceToAir & SHOOT_IN_AIR)
          mask = SCR_ST_DEF_AIR;
        else
          mask = SCR_ST_DEF_GROUND;
      }
      break;
    case REF_WALL:
    case REF_WALLCORNER:
      mask = 0;	// ignore walls for now
      break;
    case REF_RESEARCH:
    case REF_RESEARCH_MODULE:
      mask = SCR_ST_RESEARCH;
      break;
    case REF_REPAIR_FACILITY:
      mask = SCR_ST_REPAIR_FACILITY;
      break;
    case REF_COMMAND_CONTROL:
      mask = SCR_ST_COMMAND_CONTROL;
      break;
    case REF_CYBORG_FACTORY:
      mask = SCR_ST_CYBORG_FACTORY;
      break;
    case REF_VTOL_FACTORY:
      mask = SCR_ST_VTOL_FACTORY;
      break;
    case REF_REARM_PAD:
      mask = SCR_ST_REARM_PAD;
      break;
    case REF_MISSILE_SILO:
      //don't want the assert!
      mask = 0;
      break;
    case REF_LAB:
    case REF_BRIDGE:
    case REF_DEMOLISH:
    case REF_BLASTDOOR: default:
      Fatal("scrStructTargetMask: unknown or invalid target structure type");
  }

  return mask;
}

// prioritise structure targets
void scrStructTargetPriority(STRUCTURE** ppsTarget, STRUCTURE* psCurr)
{
  // skip walls unless they are explicitly asked for
  if (scrStructPref & SCR_ST_WALL || (psCurr->pStructureType->type != REF_WALL && psCurr->pStructureType->type !=
    REF_WALLCORNER))
    *ppsTarget = psCurr;
}

uint32_t scrDroidTargetMask(DROID* psDroid)
{
  uint32_t mask = 0;

  // get the turret type
  switch (psDroid->droidType)
  {
    case DROID_PERSON:
    case DROID_CYBORG:
    case DROID_CYBORG_SUPER:
    case DROID_WEAPON:
      //if (psDroid->numWeaps > 0)
      if (psDroid->asWeaps[0].nStat > 0)
      {
        WEAPON_STATS* psWStats = &asWeaponStats[psDroid->asWeaps[0].nStat];
        if (!proj_Direct(psWStats))
          mask |= SCR_DT_WEAP_IDF;
        else if (psWStats->surfaceToAir & SHOOT_IN_AIR)
          mask |= SCR_DT_WEAP_AIR;
        else
          mask |= SCR_DT_WEAP_GROUND;
      }
      else
        mask |= SCR_DT_SENSOR;
      break;
    case DROID_SENSOR:
    case DROID_ECM:
      mask |= SCR_DT_SENSOR;
      break;
    case DROID_CONSTRUCT:
    case DROID_CYBORG_CONSTRUCT:
      mask |= SCR_DT_CONSTRUCT;
      break;
    case DROID_COMMAND:
      mask |= SCR_DT_COMMAND;
      break;
    case DROID_REPAIR:
    case DROID_CYBORG_REPAIR:
      mask |= SCR_DT_REPAIR;
      break;
    case DROID_TRANSPORTER:
      break;
    case DROID_DEFAULT:
    case DROID_ANY: default:
      Fatal("scrUnitTargetMask: unknown or invalid target unit type");
      break;
  }

  // get the body type
  BODY_STATS* psBStats = &asBodyStats[psDroid->asBits[COMP_BODY].nStat];
  switch (psBStats->size)
  {
    case SIZE_LIGHT:
      mask |= SCR_DT_LIGHT;
      break;
    case SIZE_MEDIUM:
      mask |= SCR_DT_MEDIUM;
      break;
    case SIZE_HEAVY:
      mask |= SCR_DT_HEAVY;
      break;
    case SIZE_SUPER_HEAVY:
      mask |= SCR_DT_SUPER_HEAVY;
      break;
    default:
      Fatal("scrUnitTargetMask: unknown or invalid target body size");
      break;
  }

  // get the propulsion type
  PROPULSION_STATS* psPStats = &asPropulsionStats[psDroid->asBits[COMP_PROPULSION].nStat];
  switch (psPStats->propulsionType)
  {
    case WHEELED:
      mask |= SCR_DT_WHEEL;
      break;
    case TRACKED:
      mask |= SCR_DT_TRACK;
      break;
    case LEGGED:
    case JUMP:
      mask |= SCR_DT_LEGS;
      break;
    case HOVER:
      mask |= SCR_DT_HOVER;
      break;
    case LIFT:
      mask |= SCR_DT_VTOL;
      break;
    case HALF_TRACKED:
      mask |= SCR_DT_HTRACK;
      break;
    case PROPELLOR:
    case SKI: default:
      Fatal("scrUnitTargetMask: unknown or invalid target unit propulsion type");
      break;
  }

  return mask;
}

// prioritise droid targets
void scrDroidTargetPriority(DROID** ppsTarget, DROID* psCurr)
{
  // priority to things with weapons
  if (*ppsTarget == nullptr ||
    //((*ppsTarget)->numWeaps == 0) )
    (*ppsTarget)->asWeaps[0].nStat == 0)
    *ppsTarget = psCurr;
}

// what type of object for scrTargetInArea
enum
{
  SCR_TAR_STRUCT,
  SCR_TAR_DROID,
};

// get target mask function for scrTargetInArea
using TARGET_MASK = uint32_t(*)(BASE_OBJECT*);

// see if one target is preferable to another
using TARGET_PREF = void(*)(BASE_OBJECT**, BASE_OBJECT*);

// generic find a target in an area given preference data
BASE_OBJECT* scrTargetInArea(int32_t tarPlayer, int32_t visPlayer, int32_t tarType, int32_t cluster, int32_t x1, int32_t y1, int32_t x2,
                             int32_t y2)
{
  BASE_OBJECT *psTarget;
  int32_t temp;
  bool bVisCheck;
  TARGET_MASK getTargetMask;
  TARGET_PREF targetPriority;
  uint32_t prefer, ignore;

  if (tarPlayer < 0 || tarPlayer >= MAX_PLAYERS)
  {
    Fatal("scrTargetInArea: invalid target player number");
    return nullptr;
  }

  if (x1 > x2)
  {
    temp = x2;
    x2 = x1;
    x1 = temp;
  }
  if (y1 > y2)
  {
    temp = y2;
    y2 = y1;
    y1 = temp;
  }

  // see if a visibility check is required and for which player
  if (visPlayer < 0 || visPlayer >= MAX_PLAYERS)
    bVisCheck = false;
  else
    bVisCheck = true;
  bVisCheck = false;

  std::vector<BASE_OBJECT*> targetList;

  // see which target type to use
  switch (tarType)
  {
    case SCR_TAR_STRUCT:
      getTargetMask = (TARGET_MASK)scrStructTargetMask;
      targetPriority = (TARGET_PREF)scrStructTargetPriority;
      prefer = scrStructPref;
      ignore = scrStructIgnore;
      for (STRUCTURE* psStruct : apsStructLists[tarPlayer])
        targetList.push_back((BASE_OBJECT*)psStruct);
      break;
    case SCR_TAR_DROID:
      getTargetMask = (TARGET_MASK)scrDroidTargetMask;
      targetPriority = (TARGET_PREF)scrDroidTargetPriority;
      prefer = scrDroidPref;
      ignore = scrDroidIgnore;
      for (DROID* psDroid : apsDroidLists[tarPlayer])
        targetList.push_back((BASE_OBJECT*)psDroid);
      break;
    default:
      Fatal("scrTargetInArea: invalid target type");
      return nullptr;
  }

  psTarget = nullptr;
  for (BASE_OBJECT* psCurr : targetList)
  {
    if ((!bVisCheck || psCurr->visible[visPlayer]) && (cluster == 0 || psCurr->cluster == cluster) && static_cast<int32_t>(psCurr->
      x) >= x1 && static_cast<int32_t>(psCurr->x) <= x2 && static_cast<int32_t>(psCurr->y) >= y1 && static_cast<int32_t>(psCurr->
      y) <= y2)
    {
      uint32_t tarMask = getTargetMask(psCurr);
      if (tarMask & ignore)
        // skip any that match ignore
        continue;
      if (tarMask & prefer)
      {
        // got a prefered target - go with that
        psTarget = psCurr;
        break;
      }
      // see if the current target has priority over the previous one
      targetPriority(&psTarget, psCurr);
    }
  }

  return psTarget;
}

// get a structure target in an area using the preferences
bool scrStructTargetInArea(void)
{
  int32_t x1, y1, x2, y2;
  int32_t tarPlayer, visPlayer;

  if (!stackPopParams(6, VAL_INT, &tarPlayer, VAL_INT, &visPlayer, VAL_INT, &x1, VAL_INT, &y1, VAL_INT, &x2, VAL_INT, &y2))
    return false;

  auto psTarget = (STRUCTURE*)scrTargetInArea(tarPlayer, visPlayer, SCR_TAR_STRUCT, 0, x1, y1, x2, y2);

  if (!stackPushResult(static_cast<INTERP_TYPE>(ST_STRUCTURE), (uint32_t)psTarget))
    return false;

  return true;
}

// get a structure target on the map using the preferences
bool scrStructTargetOnMap(void)
{
  int32_t tarPlayer, visPlayer;

  if (!stackPopParams(2, VAL_INT, &tarPlayer, VAL_INT, &visPlayer))
    return false;

  auto psTarget = (STRUCTURE*)scrTargetInArea(tarPlayer, visPlayer, SCR_TAR_STRUCT, 0, scrollMinX * TILE_UNITS,
                                              scrollMinY * TILE_UNITS, scrollMaxX * TILE_UNITS, scrollMaxY * TILE_UNITS);

  if (!stackPushResult(static_cast<INTERP_TYPE>(ST_STRUCTURE), (uint32_t)psTarget))
    return false;

  return true;
}

// get a droid target in an area using the preferences
bool scrDroidTargetInArea(void)
{
  int32_t x1, y1, x2, y2;
  int32_t tarPlayer, visPlayer;

  if (!stackPopParams(6, VAL_INT, &tarPlayer, VAL_INT, &visPlayer, VAL_INT, &x1, VAL_INT, &y1, VAL_INT, &x2, VAL_INT, &y2))
    return false;

  auto psTarget = (DROID*)scrTargetInArea(tarPlayer, visPlayer, SCR_TAR_DROID, 0, x1, y1, x2, y2);

  if (!stackPushResult(static_cast<INTERP_TYPE>(ST_DROID), (uint32_t)psTarget))
    return false;

  return true;
}

// get a droid target on the map using the preferences
bool scrDroidTargetOnMap(void)
{
  int32_t tarPlayer, visPlayer;

  if (!stackPopParams(2, VAL_INT, &tarPlayer, VAL_INT, &visPlayer))
    return false;

  auto psTarget = (DROID*)scrTargetInArea(tarPlayer, visPlayer, SCR_TAR_DROID, 0, scrollMinX * TILE_UNITS, scrollMinY * TILE_UNITS,
                                          scrollMaxX * TILE_UNITS, scrollMaxY * TILE_UNITS);

  if (!stackPushResult(static_cast<INTERP_TYPE>(ST_DROID), (uint32_t)psTarget))
    return false;

  return true;
}

// get a target from a cluster using the preferences
bool scrTargetInCluster(void)
{
  int32_t visPlayer, clusterID;

  if (!stackPopParams(2, VAL_INT, &clusterID, VAL_INT, &visPlayer))
    return false;

  if (clusterID < 0 || clusterID >= CLUSTER_MAX)
  {
    Fatal("scrTargetInCluster: invalid clusterID");
    return false;
  }

  int32_t cluster = aClusterMap[clusterID];
  int32_t tarPlayer = aClusterInfo[cluster] & CLUSTER_PLAYER_MASK;
  int32_t tarType = aClusterInfo[cluster] & CLUSTER_DROID ? SCR_TAR_DROID : SCR_TAR_STRUCT;

  BASE_OBJECT* psTarget = scrTargetInArea(tarPlayer, visPlayer, tarType, cluster, scrollMinX * TILE_UNITS, scrollMinY * TILE_UNITS,
                                          scrollMaxX * TILE_UNITS, scrollMaxY * TILE_UNITS);

  if (!stackPushResult(static_cast<INTERP_TYPE>(ST_BASEOBJECT), (uint32_t)psTarget))
    return false;

  return true;
}

// ********************************************************************************************
// ********************************************************************************************
// Additional Skirmish Code for superduper skirmish games may99
// ********************************************************************************************
// ********************************************************************************************

bool scrSkCanBuildTemplate(void)
{
  int32_t player, structure, templ;

  if (!stackPopParams(3, VAL_INT, &player, ST_STRUCTURE, &structure, ST_TEMPLATE, &templ))
    return false;

  auto psTempl = (DROID_TEMPLATE*)templ;
  auto psStructure = (STRUCTURE*)structure;

  // is factory big enough?
  if (!validTemplateForFactory(psTempl, psStructure))
    goto failTempl;

  if ((&asBodyStats[psTempl->asParts[COMP_BODY]])->size > ((FACTORY*)psStructure->pFunctionality)->capacity)
    goto failTempl;

  // is every component from template available?
  // body available.
  if (apCompLists[player][COMP_BODY][psTempl->asParts[COMP_BODY]] != AVAILABLE)
    goto failTempl;

  // propulsion method available.
  if (apCompLists[player][COMP_PROPULSION][psTempl->asParts[COMP_PROPULSION]] != AVAILABLE)
    goto failTempl;

  // weapon/sensor

  switch (droidTemplateType(psTempl))
  {
    case DROID_CYBORG:		        // cyborg-type thang.. no need to check weapon.
    case DROID_CYBORG_SUPER:		// super cyborg-type thang
      break;
    case DROID_WEAPON:
      if (apCompLists[player][COMP_WEAPON][psTempl->asWeaps[0]] != AVAILABLE)
        goto failTempl;
      break;
    case DROID_SENSOR:
      if (apCompLists[player][COMP_SENSOR][psTempl->asParts[COMP_SENSOR]] != AVAILABLE)
        goto failTempl;
      break;
    case DROID_ECM:
      if (apCompLists[player][COMP_ECM][psTempl->asParts[COMP_ECM]] != AVAILABLE)
        goto failTempl;
      break;
    case DROID_REPAIR:
      if (apCompLists[player][COMP_REPAIRUNIT][psTempl->asParts[COMP_REPAIRUNIT]] != AVAILABLE)
        goto failTempl;
      break;

    case DROID_COMMAND:
    case DROID_CONSTRUCT:	        // Constructor droid
    case DROID_PERSON:		        // person
    case DROID_CYBORG_CONSTRUCT:	// cyborg-construct thang
    case DROID_CYBORG_REPAIR:		// cyborg-repair thang
    case DROID_TRANSPORTER:	        // guess what this is!
    case DROID_DEFAULT:		        // Default droid
    case DROID_ANY: default: Fatal("scrSkCanBuildTemplate: Unhandled template type");
      break;
  }

  if (!stackPushResult(VAL_BOOL, true))		// yes
    return false;
  return true;

failTempl:
  if (!stackPushResult(VAL_BOOL, false))		// no
    return false;
  return true;
}

// ********************************************************************************************
// locate the enemy
// gives a target location given a player to attack.
bool scrSkLocateEnemy(void)
{
  int32_t player;//,*x,*y;
  STRUCTURE* psStruct = nullptr;

  if (!stackPopParams(1, VAL_INT, &player))
    return false;

  // find where the player has some structures..	// factories or hq.
  for (STRUCTURE* psCheck : apsStructLists[player])
  {
    if (psCheck->pStructureType->type == REF_HQ || psCheck->pStructureType->type
         == REF_FACTORY || psCheck->pStructureType->type == REF_CYBORG_FACTORY || psCheck->pStructureType->type ==
         REF_VTOL_FACTORY)
    {
      psStruct = psCheck;
      break;
    }
  }

  // set the x and y accordingly..
  if (psStruct)
  {
    if (!stackPushResult(static_cast<INTERP_TYPE>(ST_BASEOBJECT), (int32_t)psStruct))		// success!
      return false;
  }
  else
  {
    if (!stackPushResult(static_cast<INTERP_TYPE>(ST_BASEOBJECT), 0))		// part success
      return false;
  }
  return true;
}

// ********************************************************************************************

bool skTopicAvail(uint16_t inc, uint32_t player)
{
  PLAYER_RESEARCH* pPlayerRes = asPlayerResList[player];

  //if the topic is possible and has not already been researched - add to list
  if (IsResearchPossible(&pPlayerRes[inc]))
  {
    if (IsResearchCompleted(&pPlayerRes[inc]) == false && IsResearchStarted(&pPlayerRes[inc]) == false)
      return true;
  }

  // make sure that the research is not completed  or started by another researchfac 
  if (IsResearchCompleted(&pPlayerRes[inc]) == false && IsResearchStarted(&pPlayerRes[inc]) == false)
  {
    // Research is not completed  ... also  it has not been started by another researchfac

    //if there aren't any PR's - go to next topic
    if (!asResearch[inc].numPRRequired)
      return false;

    //check for pre-requisites
    bool bPRFound = true;
    for (uint32_t incPR = 0; incPR < asResearch[inc].numPRRequired; incPR++)
    {
      if (IsResearchCompleted(&pPlayerRes[asResearch[inc].pPRList[incPR]]) == 0)
      {
        //if haven't pre-requisite - quit checking rest
        bPRFound = false;
        break;
      }
    }
    if (!bPRFound)
      //if haven't pre-requisites, skip the rest of the checks
      return false;

    //check for structure effects
    bool bStructFound = true;
    for (uint32_t incS = 0; incS < asResearch[inc].numStructures; incS++)
    {
      //if (!checkStructureStatus(asStructureStats + asResearch[inc].
      //	pStructList[incS], playerID, SS_BUILT))
      if (!checkSpecificStructExists(asResearch[inc].pStructList[incS], player))
      {
        //if not built, quit checking
        bStructFound = false;
        break;
      }
    }
    if (!bStructFound)
      //if haven't all structs built, skip to next topic
      return false;

    return true;
  }
  return false;
}

// ********************************************************************************************
bool scrSkDoResearch(void)
{
  int32_t structure, player, bias;//,timeToResearch;//,*x,*y;
  uint16_t i;

  char sTemp[128];

  if (!stackPopParams(3, ST_STRUCTURE, &structure, VAL_INT, &player, VAL_INT, &bias))
    return false;

  auto psBuilding = (STRUCTURE*)structure;
  auto psResFacilty = (RESEARCH_FACILITY*)psBuilding->pFunctionality;

  if (psResFacilty->psSubject != nullptr)
    // not finshed yet..
    return true;

  // choose a topic to complete.
  for (i = 0; i < numResearch; i++)
  {
    if (skTopicAvail(i, player))
      break;
  }

  if (i != numResearch)
  {
    RESEARCH* pResearch = asResearch + i;
    PLAYER_RESEARCH* pPlayerRes = asPlayerResList[player] + i;
    psResFacilty->psSubject = (BASE_STATS*)pResearch;		  //set the subject up

    if (IsResearchCancelled(pPlayerRes))
      psResFacilty->powerAccrued = pResearch->researchPower;//set up as if all power available for cancelled topics
    else
      psResFacilty->powerAccrued = 0;

    MakeResearchStarted(pPlayerRes);
    psResFacilty->timeStarted = ACTION_START_TIME;
    psResFacilty->timeStartHold = 0;
    psResFacilty->timeToResearch = pResearch->researchPoints / psResFacilty->researchPoints;
    if (psResFacilty->timeToResearch == 0)
      psResFacilty->timeToResearch = 1;

    sprintf(sTemp, "player:%d starts topic: %s", player, asResearch[i].pName);
    NETlogEntry(sTemp, 0, 0);
  }

  return true;
  /*
    // do it.
    if(i != numResearch)
    {
      researchResult(i,(uint8_t)player,FALSE);
      
      sprintf(sTemp,"player:%d did topic: %s",player, asResearch[i].pName );
      NETlogEntry(sTemp,0,0);
  
      SendResearch((uint8_t)player,i );
    }
  
    // set delay for next topic.
  
    
    timeToResearch = (asResearch+i)->researchPoints / ((RESEARCH_FACILITY*)psResearch->pFunctionality)->researchPoints;;
    
    if (!stackPushResult(VAL_INT, timeToResearch))		// return time to do it..
    {
      return FALSE;
    }
  */

  //	UDWORD				count;
}

// ********************************************************************************************
bool scrSkVtolEnableCheck(void)
{
  int32_t player;
  uint32_t i;

  if (!stackPopParams(1, VAL_INT, &player))
    return false;

  // vtol factory
  for (i = 0; i < numStructureStats && asStructureStats[i].type != REF_VTOL_FACTORY; i++);
  if (i < numStructureStats && apStructTypeLists[player][i] == AVAILABLE)
  {
    // vtol propulsion
    for (i = 0; i < numPropulsionStats; i++)
    {
      if (asPropulsionStats[i].propulsionType == LIFT && apCompLists[player][COMP_PROPULSION][i] == AVAILABLE)
      {
        if (!stackPushResult(VAL_BOOL, true))		// success!
          return false;
        return true;
      }
    }
  }

  if (!stackPushResult(VAL_BOOL, false))		// success!
    return false;
  return true;
}

// ********************************************************************************************
bool scrSkGetFactoryCapacity(void)
{
  int32_t count = 0, structure;

  if (!stackPopParams(1, ST_STRUCTURE, &structure))
    return false;
  auto psStructure = (STRUCTURE*)structure;

  if (psStructure && StructIsFactory(psStructure))
    count = ((FACTORY*)psStructure->pFunctionality)->capacity;

  if (!stackPushResult(VAL_INT, count))
    return false;
  return true;
}

// ********************************************************************************************
bool scrSkDifficultyModifier(void)
{
  int32_t player;

  if (!stackPopParams(1, VAL_INT, &player))
    return false;

  // power modifier
  int32_t amount = game.skDiff[player] * 40;		//(0-20)*25			
  if (amount > 0)
    addPower(player, amount);
  else
    usePower(player, 0 - amount);

  //research modifier.??
  for (STRUCTURE* psStr : apsStructLists[player])
  {
    //		subtract 0 - 60% off the time to research.
    if (psStr->pStructureType->type == REF_RESEARCH)
    {
      auto psResFacility = (RESEARCH_FACILITY*)psStr->pFunctionality;

      /*if(psResFacility->timeToResearch )
			{
				amount = psResFacility->timeToResearch;
				psResFacility->timeToResearch  = amount - ( (amount*3*game.skDiff[player])/100);
			}*/
      //this is not appropriate now the timeToResearch is not used - 10/06/99 so...
      //add 0-60% to the amount required to research
      if (psResFacility->psSubject)
      {
        PLAYER_RESEARCH* pPlayerRes = asPlayerResList[player] + (((RESEARCH*)psResFacility->psSubject)->ref - REF_RESEARCH_START);
        pPlayerRes->currentPoints += ((RESEARCH*)psResFacility->psSubject)->researchPoints * 3 * game.skDiff[player] / 100;
      }
    }
  }

  //free stuff??

  return true;
}

// ********************************************************************************************
// return a good place to build a defence, given a starting point

bool scrSkDefenseLocation(void)
{
  int32_t *pX, *pY, statIndex, statIndex2;
  uint32_t x, y, gX, gY, dist, player, nearestSoFar, count;
  GATEWAY* psChosenGate;
  DROID* psDroid;
  uint32_t x1, x2, x3, x4, y1, y2, y3, y4;
  bool noWater;

  if (!stackPopParams(6, VAL_REF | VAL_INT, &pX, VAL_REF | VAL_INT, &pY, ST_STRUCTURESTAT, &statIndex, ST_STRUCTURESTAT,
                      &statIndex2, ST_DROID, &psDroid, VAL_INT, &player))
    return false;

  if (player >= MAX_PLAYERS)
    Fatal("scrSkDefenseLocation:player number is too high");

  auto psStats = (BASE_STATS*)(asStructureStats + statIndex);
  auto psWStats = (BASE_STATS*)(asStructureStats + statIndex2);

  // check for wacky coords.
  if (*pX < 0 || *pX > static_cast<int32_t>(mapWidth << TILE_SHIFT) || *pY < 0 || *pY > static_cast<int32_t>(mapHeight << TILE_SHIFT))
    goto failed;

  x = *pX >> TILE_SHIFT;					// change to tile coords.
  y = *pY >> TILE_SHIFT;

  // go down the gateways, find the nearest gateway with >1 empty tiles
  nearestSoFar = UINT32_MAX;
  psChosenGate = nullptr;
  for (GATEWAY* psGate = psGateways; psGate; psGate = psGate->psNext)
  {
    count = 0;
    noWater = true;
    // does it have >1 tile unoccupied.
    if (psGate->x1 == psGate->x2)
    {// vert
      gX = psGate->x1;
      for (gY = psGate->y1; gY <= psGate->y2; gY++)
      {
        if (!TILE_OCCUPIED(mapTile(gX,gY)))
          count++;
        if (TERRAIN_TYPE(mapTile(gX,gY)) == TER_WATER)
          noWater = false;
      }
    }
    else
    {// horiz
      gY = psGate->y1;
      for (gX = psGate->x1; gX <= psGate->x2; gX++)
      {
        if (!TILE_OCCUPIED(mapTile(gX,gY)))
          count++;
        if (TERRAIN_TYPE(mapTile(gX,gY)) == TER_WATER)
          noWater = false;
      }
    }
    if (count > 1 && noWater)
    {	// ok it's free. Is it the nearest one yet?
      /* Get gateway midpoint */
      gX = (psGate->x1 + psGate->x2) / 2;
      gY = (psGate->y1 + psGate->y2) / 2;
      /* Estimate the distance to it */
      dist = dirtySqrt(x, y, gX, gY);
      /* Is it best we've found? */
      if (dist < nearestSoFar && dist < 30)
      {
        /* Yes, then keep a record of it */
        nearestSoFar = dist;
        psChosenGate = psGate;
      }
    }
  }

  if (!psChosenGate)	// we have a gateway.
    goto failed;

  // find an unnocupied tile on that gateway.
  if (psChosenGate->x1 == psChosenGate->x2)
  {// vert
    gX = psChosenGate->x1;
    for (gY = psChosenGate->y1; gY <= psChosenGate->y2; gY++)
    {
      if (!TILE_OCCUPIED(mapTile(gX,gY)))
      {
        y = gY;
        x = gX;
        break;
      }
    }
  }
  else
  {// horiz
    gY = psChosenGate->y1;
    for (gX = psChosenGate->x1; gX <= psChosenGate->x2; gX++)
    {
      if (!TILE_OCCUPIED(mapTile(gX,gY)))
      {
        y = gY;
        x = gX;
        break;
      }
    }
  }

  // back to world coords and store result.
  *pX = (x << TILE_SHIFT) + TILE_UNITS / 2;		// return centre of tile.
  *pY = (y << TILE_SHIFT) + TILE_UNITS / 2;

  if (!stackPushResult(VAL_BOOL,true))		// success
    return false;

  // order the droid to build two walls, one either side of the gateway.
  // or one in the case of a 2 size gateway.

  x = (psChosenGate->x1 + psChosenGate->x2) / 2;
  y = (psChosenGate->y1 + psChosenGate->y2) / 2;

  x1 = (psChosenGate->x1 << TILE_SHIFT) + TILE_UNITS / 2;
  y1 = (psChosenGate->y1 << TILE_SHIFT) + TILE_UNITS / 2;

  if (psChosenGate->x1 == psChosenGate->x2)
  {
    x2 = x1;
    y2 = ((y - 1) << TILE_SHIFT) + TILE_UNITS / 2;
    x3 = x1;
    y3 = ((y + 1) << TILE_SHIFT) + TILE_UNITS / 2;
  }
  else
  {
    x2 = ((x - 1) << TILE_SHIFT) + TILE_UNITS / 2;
    y2 = y1;
    x3 = ((x + 1) << TILE_SHIFT) + TILE_UNITS / 2;
    y3 = y1;
  }
  x4 = (psChosenGate->x2 << TILE_SHIFT) + TILE_UNITS / 2;
  y4 = (psChosenGate->y2 << TILE_SHIFT) + TILE_UNITS / 2;

  // first section.
  if (x1 == x2 && y1 == y2)
    orderDroidStatsLoc(psDroid, DORDER_BUILD, psWStats, x1, y1);
  else
    orderDroidStatsTwoLoc(psDroid, DORDER_LINEBUILD, psWStats, x1, y1, x2, y2);

  // second section
  if (x3 == x4 && y3 == y4)
    orderDroidStatsLocAdd(psDroid, DORDER_BUILD, psWStats, x3, y3);
  else
    orderDroidStatsTwoLocAdd(psDroid, DORDER_LINEBUILD, psWStats, x3, y3, x4, y4);

  return true;

failed:
  if (!stackPushResult(VAL_BOOL,false))		// failed!
    return false;
  return true;
}

bool scrSkFireLassat(void)
{
  int32_t player;
  BASE_OBJECT* psObj;

  if (!stackPopParams(2, VAL_INT, &player, ST_BASEOBJECT, &psObj))
    return false;

  if (psObj)
    orderStructureObj(player, psObj);

  return true;
}
