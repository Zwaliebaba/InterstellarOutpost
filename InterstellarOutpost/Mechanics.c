#include "pch.h"
/*
 * Mechanics.c
 *
 * Game world mechanics.
 *
 */

/* extra structures required for demo */
//#define DEMO

#include "Mechanics.h"
#include "Droid.h"

#include "Stats.h"
#include "Structure.h"
#include "deliverance.h"
#include "feature.h"
#include "objmem.h"
#include "projectile.h"

BOOL gameStatStart(void);
void gameStatEnd(void);

/* Initialize the mechanics system */
//BOOL mechInitialize(void)
//{
//	UBYTE	*pFileData;
//	UDWORD	fileSize;

/* Initialize the map */
/*if (!loadFile("blank.map", &pFileData, &fileSize))
{
  return FALSE;
}

if (!mapLoad(pFileData, fileSize))
{
  return FALSE;
}

free(pFileData); */

//load all the component stats from the access database
/*if (!loadStats())
{
  return FALSE;
}*/

//load the droid Templates
/*if (!loadDroidTemplates())
{
  return FALSE;
}*/

/*if (!loadFunctionStats())
{
  return FALSE;
}*/

/*if (!loadStructureStats())
{
  return FALSE;
}*/

/*if (!loadStructureWeapons())
{
  return FALSE;
}

if (!loadStructureFunctions())
{
  return FALSE;
}*/

//load the research stats - must have loaded the structure and functions stats first
/*	if (!loadResearch())
	{
		return FALSE;
	}
*/
/*the template weapons and programs should have been read in through the wrf file by now
 so calculate build points and power points*/
//initTemplatePoints(); DONE IN SAVE GAME NOW SINCE ALWAYS STARTING IN ONE

//sets up the initial game stats - what the player's got etc
//	gameStatStart();	- moved to data.c when stats are loaded from WRF - John.

/*set up the Power levels for each player - again this is set up in load game now*/
//initPlayerPower();

//	return TRUE;
//}

/* Shutdown the mechanics system */
BOOL mechShutdown(void)
{
  //	UDWORD	i;
  //	DROID	*psCurr;
  BASE_OBJECT* psNext;

  /*	for(i=0; i<MAX_PLAYERS; i++)
	{
		for(psCurr=apsDroidLists[i]; psCurr != NULL; psCurr = psCurr->psNext)
		{
			free(psCurr->pName);
			if (psCurr->numWeaps > 0)
			{
				free(psCurr->asWeaps);
			}
			if (psCurr->numProgs > 0)
			{
				free(psCurr->asProgs);
			}
		}
	}*/

  for (BASE_OBJECT* psObj = psDestroyedObj; psObj; psObj = psNext)
  {
    psNext = psObj->psNext;
    if (psObj->type == OBJ_DROID)
    {
      /*	free(((DROID *)psObj)->pName);
        if (((DROID *)psObj)->numWeaps > 0)
        {
          free(((DROID *)psObj)->asWeaps);
        }
        if (((DROID *)psObj)->numProgs > 0)
        {
          free(((DROID *)psObj)->asProgs);
        }*/
      droidRelease((DROID*)psObj);
      heapFree(psDroidHeap, (DROID*)psObj);
    }
    if (psObj->type == OBJ_STRUCTURE)
    {
      structureRelease((STRUCTURE*)psObj);
      heapFree(psStructHeap, (STRUCTURE*)psObj);
    }
    if (psObj->type == OBJ_FEATURE)
    {
      featureRelease((FEATURE*)psObj);
      heapFree(psFeatureHeap, (FEATURE*)psObj);
    }
  }
  psDestroyedObj = NULL;

  //Free the space allocated for the players lists
  //	gameStatEnd();

  return TRUE;
}

// Allocate the list for a component
BOOL allocComponentList(const COMPONENT_TYPE type, const SDWORD number)
{
  //allocate the space for the Players' component lists
  for (SDWORD inc = 0; inc < MAX_PLAYERS; inc++)
  {
    apCompLists[inc][type] = (UBYTE*)malloc(sizeof(UBYTE) * number);
    if (apCompLists[inc][type] == NULL)
    {
      Fatal("Out of memory assigning Player Component Lists");
      return FALSE;
    }

    //initialise the players' lists
    for (SDWORD comp = 0; comp < number; comp++)
      apCompLists[inc][type][comp] = UNAVAILABLE;
  }

  return TRUE;
}

// release all the component lists
void freeComponentLists(void)
{
  for (UDWORD inc = 0; inc < MAX_PLAYERS; inc++)
  {
    //free the component lists
    free(apCompLists[inc][COMP_BODY]);
    free(apCompLists[inc][COMP_BRAIN]);
    free(apCompLists[inc][COMP_PROPULSION]);
    free(apCompLists[inc][COMP_SENSOR]);
    free(apCompLists[inc][COMP_ECM]);
    free(apCompLists[inc][COMP_REPAIRUNIT]);
    free(apCompLists[inc][COMP_CONSTRUCT]);
    free(apCompLists[inc][COMP_WEAPON]);
    //free(apCompLists[inc][COMP_PROGRAM]);
  }
}

//allocate the space for the Players' structure lists
BOOL allocStructLists(void)
{
  for (SDWORD inc = 0; inc < MAX_PLAYERS; inc++)
  {
    if (numStructureStats)
    {
      apStructTypeLists[inc] = (UBYTE*)malloc(sizeof(UBYTE) * numStructureStats);
      if (apStructTypeLists[inc] == NULL)
      {
        Fatal("Out of memory assigning Player Structure Lists");
        return FALSE;
      }
      for (SDWORD stat = 0; stat < (SDWORD)numStructureStats; stat++)
        apStructTypeLists[inc][stat] = UNAVAILABLE;
    }
    else
      apStructTypeLists[inc] = NULL;
  }

  return TRUE;
}

// release the structure lists
void freeStructureLists(void)
{
  for (UDWORD inc = 0; inc < MAX_PLAYERS; inc++)
  {
    //free the structure lists
    if (apStructTypeLists[inc])
      free(apStructTypeLists[inc]);
  }
}

//initialises the players list for the start of the DEMO
BOOL gameStatStart(void)
{
  BOOL builtRes = FALSE, builtGen = FALSE;
  return TRUE;
}

void gameStatEnd(void)
{
  for (UDWORD inc = 0; inc < MAX_PLAYERS; inc++)
  {
    //free the component lists
    free(apCompLists[inc][COMP_BODY]);
    free(apCompLists[inc][COMP_BRAIN]);
    free(apCompLists[inc][COMP_PROPULSION]);
    free(apCompLists[inc][COMP_SENSOR]);
    free(apCompLists[inc][COMP_ECM]);
    free(apCompLists[inc][COMP_REPAIRUNIT]);
    free(apCompLists[inc][COMP_CONSTRUCT]);
    free(apCompLists[inc][COMP_WEAPON]);
    //free(apCompLists[inc][COMP_PROGRAM]);

    //free the structure lists
    if (apStructTypeLists[inc])
      free(apStructTypeLists[inc]);
  }
}

//TEST FUNCTION - MAKE EVERYTHING AVAILABLE
void makeAllAvailable(void)
{
  UDWORD comp;

  for (UDWORD i = 0; i < MAX_PLAYERS; i++)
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
