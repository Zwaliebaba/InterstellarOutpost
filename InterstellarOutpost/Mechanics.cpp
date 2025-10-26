#include "pch.h"
#include "Mechanics.h"
#include "deliverance.h"
#include "power.h"
#include "projectile.h"
#include "Stats.h"
#include "Structure.h"

/* Shutdown the mechanics system */
BOOL mechShutdown(void)
{
  BASE_OBJECT* psObj,* psNext;

  for (psObj = psDestroyedObj; psObj; psObj = psNext)
  {
    psNext = psObj->psNext;
    if (psObj->type == OBJ_DROID)
    {
      droidRelease((DROID*)psObj);
      delete psObj;
    }
    if (psObj->type == OBJ_STRUCTURE)
    {
      structureRelease((STRUCTURE*)psObj);
      delete psObj;
    }
    if (psObj->type == OBJ_FEATURE)
    {
      featureRelease((FEATURE*)psObj);
      delete psObj;
    }
  }
  psDestroyedObj = nullptr;

  return TRUE;
}

// Allocate the list for a component
BOOL allocComponentList(COMPONENT_TYPE type, SDWORD number)
{
  SDWORD inc, comp;

  //allocate the space for the Players' component lists
  for (inc = 0; inc < MAX_PLAYERS; inc++)
  {
    apCompLists[inc][type] = static_cast<uint8_t*>(MALLOC(sizeof(uint8_t) * number));
    if (apCompLists[inc][type] == nullptr)
    {
      DBERROR(("Out of memory assigning Player Component Lists"));
      return FALSE;
    }

    //initialise the players' lists
    for (comp = 0; comp < number; comp++)
      apCompLists[inc][type][comp] = UNAVAILABLE;
  }

  return TRUE;
}

// release all the component lists
void freeComponentLists(void)
{
  UDWORD inc;

  for (inc = 0; inc < MAX_PLAYERS; inc++)
  {
    //free the component lists
    FREE(apCompLists[inc][COMP_BODY]);
    FREE(apCompLists[inc][COMP_BRAIN]);
    FREE(apCompLists[inc][COMP_PROPULSION]);
    FREE(apCompLists[inc][COMP_SENSOR]);
    FREE(apCompLists[inc][COMP_ECM]);
    FREE(apCompLists[inc][COMP_REPAIRUNIT]);
    FREE(apCompLists[inc][COMP_CONSTRUCT]);
    FREE(apCompLists[inc][COMP_WEAPON]);
    //FREE(apCompLists[inc][COMP_PROGRAM]);
  }
}

//allocate the space for the Players' structure lists
BOOL allocStructLists(void)
{
  SDWORD inc, stat;

  for (inc = 0; inc < MAX_PLAYERS; inc++)
    if (numStructureStats)
    {
      apStructTypeLists[inc] = static_cast<uint8_t*>(MALLOC(sizeof(uint8_t) * numStructureStats));
      if (apStructTypeLists[inc] == nullptr)
      {
        DBERROR(("Out of memory assigning Player Structure Lists"));
        return FALSE;
      }
      for (stat = 0; stat < static_cast<SDWORD>(numStructureStats); stat++)
        apStructTypeLists[inc][stat] = UNAVAILABLE;
    }
    else
      apStructTypeLists[inc] = nullptr;

  return TRUE;
}

// release the structure lists
void freeStructureLists(void)
{
  UDWORD inc;

  for (inc = 0; inc < MAX_PLAYERS; inc++)
    //free the structure lists
    if (apStructTypeLists[inc])
      FREE(apStructTypeLists[inc]);
}

//initialises the players list for the start of the DEMO

//TEST FUNCTION - MAKE EVERYTHING AVAILABLE
void makeAllAvailable(void)
{
  UDWORD comp, i;

  for (i = 0; i < MAX_PLAYERS; i++)
  {
    for (comp = 0; comp < numWeaponStats; comp++)
      apCompLists[i][COMP_WEAPON][comp] = AVAILABLE;
    for (comp = 0; comp < numBodyStats; comp++)
      apCompLists[i][COMP_BODY][comp] = AVAILABLE;
    for (comp = 0; comp < numPropulsionStats; comp++)
      apCompLists[i][COMP_PROPULSION][comp] = AVAILABLE;
    for (comp = 0; comp < numSensorStats; comp++)
      apCompLists[i][COMP_SENSOR][comp] = AVAILABLE;
    for (comp = 0; comp < numECMStats; comp++)
      apCompLists[i][COMP_ECM][comp] = AVAILABLE;
    for (comp = 0; comp < numConstructStats; comp++)
      apCompLists[i][COMP_CONSTRUCT][comp] = AVAILABLE;
    for (comp = 0; comp < numBrainStats; comp++)
      apCompLists[i][COMP_BRAIN][comp] = AVAILABLE;
    for (comp = 0; comp < numRepairStats; comp++)
      apCompLists[i][COMP_REPAIRUNIT][comp] = AVAILABLE;
    /*for (comp=i; comp <numProgramStats; comp++)
		{
			apCompLists[i][COMP_PROGRAM][comp] = AVAILABLE;
		}*/

    //make all the structures available
    for (comp = 0; comp < numStructureStats; comp++)
      apStructTypeLists[i][comp] = AVAILABLE;
    //make all research availble to be performed
    for (comp = 0; comp < numResearch; comp++)
      enableResearch(&asResearch[comp], i);
  }
}
