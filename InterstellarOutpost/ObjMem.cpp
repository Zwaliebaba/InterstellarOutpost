#include "pch.h"
#include "Deliverance.h"
#include "GTime.h"
#include "HCI.h"
#include "Map.h"
#include "Objects.h"
#include "Script.h"
#include "ScriptCB.h"
#include "ScriptTabs.h"
#include "ScriptVals.h"
#include "mission.h"

#define DROID_INIT		400
#define STRUCTURE_INIT	200

#define DROID_EXT		15
#define STRUCTURE_EXT	15
#define STRUCTFUNC_INIT	50
#define STRUCTFUNC_EXT	5
#define FEATURE_INIT	145		// Surely this can be reduced.
#define FEATURE_EXT		15
#define FLAGPOS_INIT	20
#define FLAGPOS_EXT		5
#define TEMPLATE_INIT	120		// was 40 but this there is 116 templates in template.txt alone ... Arse ... 84 bytes each as well ... arse ...


#define TEMPLATE_EXT	10

int32_t factoryDeliveryPointCheck[MAX_PLAYERS][NUM_FLAG_TYPES][MAX_FACTORY];

// the initial value for the object ID
#define OBJ_ID_INIT		20000

/* The id number for the next object allocated
 * Each object will have a unique id number irrespective of type
 */
uint32_t objID;

/* The lists of objects allocated */
ObjectList<DROID> apsDroidLists[MAX_PLAYERS];
ObjectList<STRUCTURE> apsStructLists[MAX_PLAYERS];
ObjectList<FEATURE> apsFeatureLists[MAX_PLAYERS];		// Only player zero is valid for
// features
/* The list of structure functionality's required*/
FUNCTIONALITY* apsStructFuncLists[MAX_PLAYERS];
/*The list of Flag Positions allocated */
FLAG_POSITION* apsFlagPosLists[MAX_PLAYERS];

/* The list of destroyed objects */
ObjectList<BASE_OBJECT> psDestroyedObj;

#if defined(_DEBUG) && defined(_WIN32)
// store a record of units that recently died
struct MORGUE
{
  BASE_OBJECT* pMem;
  int32_t type;
  uint32_t id;
  uint32_t player;
  char aName[50];
  uint32_t died;
};

#define MAX_MORGUE		150
MORGUE asMorgue[MAX_MORGUE];
int32_t morgueEnd;

void initMorgue(void)
{
  std::fill(std::begin(asMorgue), std::end(asMorgue), MORGUE{});
  morgueEnd = 0;
}

void embalm(BASE_OBJECT* psDead)
{
  MORGUE* psSlot = asMorgue + morgueEnd;

  *psSlot = {};

  psSlot->pMem = psDead;
  psSlot->type = psDead->type;
  psSlot->id = psDead->id;
  psSlot->player = psDead->player;
  psSlot->died = psDead->died;

  char* pName = nullptr;
  switch (psDead->type)
  {
    case OBJ_DROID:
      pName = ((DROID*)psDead)->aName;
      break;
    case OBJ_STRUCTURE:
      pName = ((STRUCTURE*)psDead)->pStructureType->pName;
      break;
    case OBJ_FEATURE:
      pName = ((FEATURE*)psDead)->psStats->pName;
      break;
  }

  if (pName != nullptr)
  {
    strncpy(psSlot->aName, pName, 50);
    psSlot->aName[50] = 0;
  }
  else
    psSlot->aName[0] = 0;
  morgueEnd += 1;
  if (morgueEnd >= MAX_MORGUE)
    morgueEnd = 0;
}

#define INIT_MORGUE()	initMorgue()
#define EMBALM(x)		embalm(x)

#else
#define INIT_MORGUE()
#define EMBALM(x)
#endif

void objListIntegCheck(void);

/* Initialize the object heaps */
bool objmemInitialize(void)
{
  // reset the object ID number
  objID = OBJ_ID_INIT;

  INIT_MORGUE();

  return true;
}

/* Release the object heaps */
void objmemShutdown(void) {}

/* Release the resources held by an object before it is finally destroyed. */
static void releaseObjectResources(BASE_OBJECT* psObj)
{
  switch (psObj->type)
  {
    case OBJ_DROID:
      droidRelease((DROID*)psObj);
      break;
    case OBJ_STRUCTURE:
      structureRelease((STRUCTURE*)psObj);
      break;
    case OBJ_FEATURE:
      featureRelease((FEATURE*)psObj);
      break;
    default:
      Fatal("objmemUpdate: unknown object type in destroyed list");
  }
}

/* General housekeeping for the object system */
void objmemUpdate(void)
{
  // tell the script system about any destroyed objects
  if (!psDestroyedObj.empty())
    scrvUpdateBasePointers();

  /* Go through the destroyed objects list. Objects that were destroyed
     before this turn are freed; objects destroyed this turn get their
     destruction callback fired and are kept until the next turn. */
  auto& storage = psDestroyedObj.storage();
  for (auto it = storage.begin(); it != storage.end(); )
  {
    BASE_OBJECT* psCurr = it->get();
    if (psCurr->died != gameTime)
    {
      EMBALM(psCurr);
      releaseObjectResources(psCurr);
      // erasing the unique_ptr destroys the object through BASE_OBJECT's
      // virtual destructor
      it = storage.erase(it);
    }
    else
    {
      // do the object died callback
      psCBObjDestroyed = psCurr;
      eventFireCallbackTrigger(static_cast<TRIGGER_TYPE>(CALL_OBJ_DESTROYED));
      switch (psCurr->type)
      {
        case OBJ_DROID:
          eventFireCallbackTrigger(static_cast<TRIGGER_TYPE>(CALL_DROID_DESTROYED));
          break;
        case OBJ_STRUCTURE:
          eventFireCallbackTrigger(static_cast<TRIGGER_TYPE>(CALL_STRUCT_DESTROYED));
          break;
        case OBJ_FEATURE:
          eventFireCallbackTrigger(static_cast<TRIGGER_TYPE>(CALL_FEATURE_DESTROYED));
          break;
      }
      psCBObjDestroyed = nullptr;

      ++it;
    }
  }
}

/***************************************************************************************
 *
 * The actual object memory management functions for the different object types
 */

/***************************  DROID  *********************************/

/* Create a new droid */
bool createDroid(uint32_t player, DROID** ppsNew)
{
  ASSERT_TEXT(player<MAX_PLAYERS, "addObject: invalid player number");

  *ppsNew = NEW DROID();
  (*ppsNew)->type = OBJ_DROID;
  (*ppsNew)->id = objID << 3 | player;
  objID++;
  (*ppsNew)->player = static_cast<uint8_t>(player);
  (*ppsNew)->died = 0;
  return true;
}

/* add the droid to the Droid Lists */
void addDroid(DROID* psDroidToAdd, ObjectList<DROID> pList[MAX_PLAYERS])
{
  DROID_GROUP* psGroup;

  pList[psDroidToAdd->player].addFront(psDroidToAdd);
  /*whenever a droid gets added to a list other than the current list
  its died flag is set to NOT_CURRENT_LIST so that anything targetting
  it will cancel itself - HACK?!*/
  if (pList == apsDroidLists)
  {
    psDroidToAdd->died = false;

    // commanders have to get their group back
    if (psDroidToAdd->droidType == DROID_COMMAND)
    {
      grpCreate(&psGroup);
      if (psGroup)
        grpJoin(psGroup, psDroidToAdd);
    }
  }
}

/*destroy a droid */
void killDroid(DROID* psDel)
{
  ASSERT_TEXT(psDel->type == OBJ_DROID, "killUnit: pointer is not a unit");
  ASSERT_TEXT(psDel->player < MAX_PLAYERS, "killUnit: invalid player for unit");

  DROID* psDetached = apsDroidLists[psDel->player].detach(psDel);
  ASSERT_TEXT(psDetached != NULL, "destroyObject:" "DROID" " object not found");
  if (psDetached != nullptr)
  {
    psDestroyedObj.addFront(static_cast<BASE_OBJECT*>(psDetached));
    psDel->died = gameTime;
  }
}

/* Remove all droids */
void freeAllDroids()
{
  for (uint32_t i = 0; i < MAX_PLAYERS; i++)
  {
    for (DROID* psCurr : apsDroidLists[i])
      droidRelease(psCurr);
    apsDroidLists[i].clear();
  }
}

/*Remove a single Droid from a list*/
void removeDroid(DROID* psDroidToRemove, ObjectList<DROID> pList[MAX_PLAYERS])
{
  ASSERT_TEXT(psDroidToRemove->type == OBJ_DROID, "removeUnit: pointer is not a unit");
  ASSERT_TEXT(psDroidToRemove->player < MAX_PLAYERS, "removeUnit: invalid player for unit");

  DROID* psDetached = pList[psDroidToRemove->player].detach(psDroidToRemove);
  ASSERT_TEXT(psDetached != NULL, "removeObject:" "DROID" " object not found");

  /*whenever a droid is removed from the current list its died
  flag is set to NOT_CURRENT_LIST so that anything targetting
  it will cancel itself - HACK?!*/
  if (pList == apsDroidLists)
    psDroidToRemove->died = NOT_CURRENT_LIST;
}

/*Removes all droids that may be stored in the mission lists*/
void freeAllMissionDroids(void)
{
  for (uint32_t i = 0; i < MAX_PLAYERS; i++)
  {
    for (DROID* psCurr : mission.apsDroidLists[i])
      droidRelease(psCurr);
    mission.apsDroidLists[i].clear();
  }
}

/*Removes all droids that may be stored in the limbo lists*/
void freeAllLimboDroids(void)
{
  for (uint32_t i = 0; i < MAX_PLAYERS; i++)
  {
    for (DROID* psCurr : apsLimboDroids[i])
      droidRelease(psCurr);
    apsLimboDroids[i].clear();
  }
}

/**************************  STRUCTURE  *******************************/

/* Create a new structure */
bool createStruct(uint32_t player, STRUCTURE** ppsNew)
{
  ASSERT_TEXT(player<MAX_PLAYERS, "addObject: invalid player number");
  *ppsNew = NEW STRUCTURE();
  (*ppsNew)->type = OBJ_STRUCTURE;
  (*ppsNew)->id = objID << 3 | player;
  objID++;
  (*ppsNew)->player = static_cast<uint8_t>(player);
  (*ppsNew)->died = 0;
  return true;
}

/* add the structure to the Structure Lists */
void addStructure(STRUCTURE* psStructToAdd) { apsStructLists[psStructToAdd->player].addFront(psStructToAdd); }

/* Destroy a structure */
void killStruct(STRUCTURE* psDel)
{
  ASSERT_TEXT(psDel->type == OBJ_STRUCTURE, "killStruct: pointer is not a droid");
  ASSERT_TEXT(psDel->player < MAX_PLAYERS, "killStruct: invalid player for stucture");

  STRUCTURE* psDetached = apsStructLists[psDel->player].detach(psDel);
  ASSERT_TEXT(psDetached != NULL, "destroyObject:" "STRUCTURE" " object not found");
  if (psDetached != nullptr)
  {
    psDestroyedObj.addFront(static_cast<BASE_OBJECT*>(psDetached));
    psDel->died = gameTime;
  }
}

/* Remove heapall structures */
void freeAllStructs(void)
{
  for (uint32_t i = 0; i < MAX_PLAYERS; i++)
  {
    for (STRUCTURE* psCurr : apsStructLists[i])
      structureRelease(psCurr);
    apsStructLists[i].clear();
  }
}

/*Remove a single Structure from a list*/
void removeStructureFromList(STRUCTURE* psStructToRemove, ObjectList<STRUCTURE> pList[MAX_PLAYERS])
{
  ASSERT_TEXT(psStructToRemove->type == OBJ_STRUCTURE, "removeStructureFromList: pointer is not a structure");
  ASSERT_TEXT(psStructToRemove->player < MAX_PLAYERS, "removeStructureFromList: invalid player for structure");
  pList[psStructToRemove->player].detach(psStructToRemove);
}

/**************************  FEATURE  *********************************/

/* Create a new Feature */
bool createFeature(FEATURE** ppsNew)
{
  ASSERT_TEXT(0<MAX_PLAYERS, "addObject: invalid player number");

  *ppsNew = NEW FEATURE();
  (*ppsNew)->type = OBJ_FEATURE;
  (*ppsNew)->id = objID << 3 | 0;
  objID++;
  (*ppsNew)->player = static_cast<uint8_t>(0);
  (*ppsNew)->died = 0;
  return true;
}

/* add the feature to the Feature Lists */
void addFeature(FEATURE* psFeatureToAdd) { apsFeatureLists[psFeatureToAdd->player].addFront(psFeatureToAdd); }

/* Destroy a feature */
// set the player to 0 since features have player = maxplayers+1. This screws up DESTROY
// it's a bit of a hack, but hey, it works
void killFeature(FEATURE* psDel)
{
  ASSERT_TEXT(psDel->type == OBJ_FEATURE, "killFeature: pointer is not a feature");
  psDel->player = 0;

  FEATURE* psDetached = apsFeatureLists[psDel->player].detach(psDel);
  ASSERT_TEXT(psDetached != NULL, "destroyObject:" "FEATURE" " object not found");
  if (psDetached != nullptr)
  {
    psDestroyedObj.addFront(static_cast<BASE_OBJECT*>(psDetached));
    psDel->died = gameTime;
  }
}

/* Remove all features */
void freeAllFeatures(void)
{
  for (uint32_t i = 0; i < MAX_PLAYERS; i++)
  {
    for (FEATURE* psCurr : apsFeatureLists[i])
      featureRelease(psCurr);
    apsFeatureLists[i].clear();
  }
}

/**************************  FLAG_POSITION ********************************/

/* Create a new Flag Position */
bool createFlagPosition(FLAG_POSITION** ppsNew, uint32_t player)
{
  ASSERT_TEXT(player<MAX_PLAYERS, "createFlagPosition: invalid player number");

  *ppsNew = NEW FLAG_POSITION();
  (*ppsNew)->type = POS_DELIVERY;
  (*ppsNew)->player = player;
  (*ppsNew)->frameNumber = 0;
  (*ppsNew)->selected = false;
  return true;
}

/* add the Flag Position to the Flag Position Lists */
void addFlagPosition(FLAG_POSITION* psFlagPosToAdd)
{
  psFlagPosToAdd->psNext = apsFlagPosLists[psFlagPosToAdd->player];
  apsFlagPosLists[psFlagPosToAdd->player] = psFlagPosToAdd;
}

/* Remove a Flag Position from the Lists */
void removeFlagPosition(FLAG_POSITION* psDel)
{
  if (apsFlagPosLists[psDel->player] == psDel)
  {
    apsFlagPosLists[psDel->player] = apsFlagPosLists[psDel->player]->psNext;
    delete psDel;
  }
  else
  {
    FLAG_POSITION* psCurr;
    FLAG_POSITION* psPrev = nullptr;

    for (psCurr = apsFlagPosLists[psDel->player]; psCurr != psDel && psCurr != nullptr; psCurr = psCurr->psNext)
      psPrev = psCurr;
    ASSERT_TEXT(psCurr != NULL, "removeFlagPosition:object not found");
    if (psCurr != nullptr)
      psPrev->psNext = psCurr->psNext;

    delete psCurr;
  }
}

// free all flag positions
void freeAllFlagPositions(void)
{
  for (int32_t player = 0; player < MAX_PLAYERS; player++)
  {
    while (apsFlagPosLists[player])
    {
      FLAG_POSITION* psNext = apsFlagPosLists[player]->psNext;
      delete apsFlagPosLists[player];
      apsFlagPosLists[player] = psNext;
    }
  }
}

#ifdef _DEBUG
// check all flag positions for duplicate delivery points
void checkFactoryFlags(void)
{
  int32_t player, type, factory;

  //clear the check array
  for (player = 0; player < MAX_PLAYERS; player++)
  {
    for (type = 0; type < NUM_FLAG_TYPES; type++)
    {
      for (factory = 0; factory < MAX_FACTORY; factory++)
        factoryDeliveryPointCheck[player][type][factory] = 0;
    }
  }

  //check the flags
  for (player = 0; player < MAX_PLAYERS; player++)
  {
    FLAG_POSITION* psFlag = apsFlagPosLists[player];
    while (psFlag)
    {
      if (psFlag->type == POS_DELIVERY &&//check this is attached to a unique factory
        psFlag->factoryType != REPAIR_FLAG)
      {
        type = psFlag->factoryType;
        factory = psFlag->factoryInc;
        ASSERT_TEXT(factoryDeliveryPointCheck[player][type][factory] == 0, "DUPLICATE FACTORY DELIVERY POINT FOUND");
        factoryDeliveryPointCheck[player][type][factory] = 1;
      }
      psFlag = psFlag->psNext;
    }
  }
}
#endif

/**************************  STRUC FUNCTIONALITY ********************************/

/* Create a new Structure Functionality*/
bool createStructFunc(FUNCTIONALITY** ppsNew)
{
  *ppsNew = new FUNCTIONALITY;
  return true;
}

/*remove a structure Functionality from the heap*/
void removeStructFunc(FUNCTIONALITY* psDel) { delete psDel; }

/**************************  OBJECT ACCESS FUNCTIONALITY ********************************/

// Find a base object from it's id
//this function is similar to BOOL scrvGetBaseObj(UDWORD id, BASE_OBJECT **ppsObj)
BASE_OBJECT* getBaseObjFromId(uint32_t id)
{
  // search a droid list, descending into transporter groups
  auto searchDroids = [id](ObjectList<DROID>& list) -> BASE_OBJECT*
  {
    for (DROID* psObj : list)
    {
      if (psObj->id == id)
        return psObj;
      // if transporter check any droids in the grp
      if (psObj->droidType == DROID_TRANSPORTER)
      {
        for (DROID* psTrans = psObj->psGroup->psList; psTrans != nullptr; psTrans = psTrans->psGrpNext)
        {
          if (psTrans->id == id)
            return static_cast<BASE_OBJECT*>(psTrans);
        }
      }
    }
    return nullptr;
  };

  for (uint32_t player = 0; player < MAX_PLAYERS; player++)
  {
    if (BASE_OBJECT* psFound = searchDroids(apsDroidLists[player]))
      return psFound;
    if (BASE_OBJECT* psFound = searchDroids(mission.apsDroidLists[player]))
      return psFound;
    for (STRUCTURE* psObj : apsStructLists[player])
      if (psObj->id == id)
        return psObj;
    for (STRUCTURE* psObj : mission.apsStructLists[player])
      if (psObj->id == id)
        return psObj;
  }
  for (FEATURE* psObj : apsFeatureLists[0])
    if (psObj->id == id)
      return psObj;
  for (FEATURE* psObj : mission.apsFeatureLists[0])
    if (psObj->id == id)
      return psObj;
  if (BASE_OBJECT* psFound = searchDroids(apsLimboDroids[0]))
    return psFound;

  Fatal("getBaseObjFromId() failed for id %d", id);

  return nullptr;
}

uint32_t getRepairIdFromFlag(FLAG_POSITION* psFlag)
{
  uint32_t player = psFlag->player;

  //probably dont need to check mission list
  ObjectList<STRUCTURE>* lists[2] = { &apsStructLists[player], &mission.apsStructLists[player] };
  for (ObjectList<STRUCTURE>* pList : lists)
  {
    for (STRUCTURE* psObj : *pList)
    {
      if (psObj->pFunctionality)
      {
        if (psObj->pStructureType->type == REF_REPAIR_FACILITY)
        {
          //check for matching delivery point
          auto psRepair = (REPAIR_FACILITY*)psObj->pFunctionality;
          if (psRepair->psDeliveryPoint == psFlag)
            return psObj->id;
        }
      }
    }
  }
  Fatal("getRepairIdFromFlag() failed");

  return UINT32_MAX;
}

// check a base object exists for an ID
bool checkValidId(uint32_t id)
{
  auto searchDroids = [id](ObjectList<DROID>& list) -> bool
  {
    for (DROID* psObj : list)
    {
      if (psObj->id == id)
        return true;
      // if transporter check any droids in the grp
      if (psObj->droidType == DROID_TRANSPORTER)
      {
        for (DROID* psTrans = psObj->psGroup->psList; psTrans != nullptr; psTrans = psTrans->psGrpNext)
        {
          if (psTrans->id == id)
            return true;
        }
      }
    }
    return false;
  };

  for (uint32_t player = 0; player < MAX_PLAYERS; player++)
  {
    if (searchDroids(apsDroidLists[player]))
      return true;
    if (searchDroids(mission.apsDroidLists[player]))
      return true;
    for (STRUCTURE* psObj : apsStructLists[player])
      if (psObj->id == id)
        return true;
    for (STRUCTURE* psObj : mission.apsStructLists[player])
      if (psObj->id == id)
        return true;
  }
  for (FEATURE* psObj : apsFeatureLists[0])
    if (psObj->id == id)
      return true;
  for (FEATURE* psObj : mission.apsFeatureLists[0])
    if (psObj->id == id)
      return true;
  if (searchDroids(apsLimboDroids[0]))
    return true;

  Fatal("checkValidId() failed for id %d", id);
  return false;
}

// integrity check the lists
void objListIntegCheck(void)
{
  int32_t player;

  for (player = 0; player < MAX_PLAYERS; player += 1)
  {
    for (DROID* psCurr : apsDroidLists[player])
      ASSERT_TEXT(psCurr->type == OBJ_DROID && static_cast<int32_t>(psCurr->player) == player,
                "objListIntegCheck: misplaced object in the droid list for player %d", player);
  }
  for (player = 0; player < MAX_PLAYERS; player += 1)
  {
    for (STRUCTURE* psCurr : apsStructLists[player])
      ASSERT_TEXT(psCurr->type == OBJ_STRUCTURE && static_cast<int32_t>(psCurr->player) == player,
                "objListIntegCheck: misplaced object in the structure list for player %d", player);
  }
  for (FEATURE* psCurr : apsFeatureLists[0])
    ASSERT_TEXT(psCurr->type == OBJ_FEATURE, "objListIntegCheck: misplaced object in the feature list for player %d");
}
