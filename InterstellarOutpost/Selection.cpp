#include "pch.h"
#include "Selection.h"
#include "Console.h"
#include "Display.h"
#include "Display3d.h"
#include "DroidDef.h"
#include "Geometry.h"
#include "HCI.h"
#include "Map.h"
#include "Objects.h"
#include "StatsDef.h"
#include "WarCam.h"
#include "text.h"

// ---------------------------------------------------------------------
// EXTERNALLY REFERENCED FUNCTIONS
uint32_t selDroidSelection(uint32_t player, SELECTION_CLASS droidClass, SELECTIONTYPE droidType, bool bOnScreen);
uint32_t selDroidDeselect(uint32_t player);
uint32_t selNumSelected(uint32_t player);

// ---------------------------------------------------------------------
//  SUPPORT FUNCTIONS
uint32_t selSelectAllUnits(uint32_t player, bool bOnScreen);
uint32_t selSelectAllSameProp(uint32_t player, PROPULSION_TYPE propType, bool bOnScreen);
uint32_t selSelectAllCombat(uint32_t player, bool bOnScreen);
uint32_t selSelectAllDamaged(uint32_t player, bool bOnScreen);
uint32_t selSelectAllSame(uint32_t player, bool bOnScreen);
uint32_t selNameSelect(char* droidName, uint32_t player, bool bOnScreen);
// ---------------------------------------------------------------------
/*	
	Selects the units of a given player according to given criteria.
	It is also possible to request whether the units be onscreen or not.
*/

DROID* psOldRD = nullptr;	// pointer to last selected repair unit
DROID* psOldNS = nullptr;
STRUCTURE* psOldStruct = nullptr;

uint32_t selDroidSelection(uint32_t player, SELECTION_CLASS droidClass, SELECTIONTYPE droidType, bool bOnScreen)
{
  uint32_t retVal;
  char selInfo[255];

  /* So far, we haven't selected any */
  retVal = 0;

  /* Establish the class of selection */
  switch (droidClass)
  {
    case DS_ALL_UNITS:
      retVal = selSelectAllUnits(player, bOnScreen);
      break;
    case DS_BY_TYPE:
      switch (droidType)
      {
        case DST_VTOL:
          retVal = selSelectAllSameProp(player, LIFT, bOnScreen);
          break;
        case DST_HOVER:
          retVal = selSelectAllSameProp(player, HOVER, bOnScreen);
          break;
        case DST_WHEELED:
          retVal = selSelectAllSameProp(player, WHEELED, bOnScreen);
          break;
        case DST_TRACKED:
          retVal = selSelectAllSameProp(player, TRACKED, bOnScreen);
          break;
        case DST_HALF_TRACKED:
          retVal = selSelectAllSameProp(player, HALF_TRACKED, bOnScreen);
          break;
        case DST_ALL_COMBAT:
          retVal = selSelectAllCombat(player, bOnScreen);
          break;
        case DST_ALL_DAMAGED:
          retVal = selSelectAllDamaged(player, bOnScreen);
          break;
        case DST_ALL_SAME:
          retVal = selSelectAllSame(player, bOnScreen);
          break;
        default: ASSERT_TEXT(false,"Invalid selection type in uniDroidSelection");
      }
      break;
    default: ASSERT_TEXT(false,"Invalid selection attempt in uniDroidSelection");
      break;
  }

  /* Send back the return value */
  sprintf(selInfo, strresGetString(psStringRes, STR_GAM_UNITSEL), retVal);
  addConsoleMessage(selInfo, RIGHT_JUSTIFY);
  return (retVal);
}

// ---------------------------------------------------------------------
// Selects all units owned by the player - onscreen toggle.
uint32_t selSelectAllUnits(uint32_t player, bool bOnScreen)
{
  uint32_t count;

  selDroidDeselect(player);
  /* Go thru' all */
  count = 0;
  for (DROID* psDroid : apsDroidLists[player])
    /* Do we care about them being on screen? */
    if (bOnScreen ? droidOnScreen(psDroid, 0) : true)
      /* can select everything except transporters */
      if (psDroid->droidType != DROID_TRANSPORTER)
      {
        //					psDroid->selected = TRUE;
        SelectDroid(psDroid);
        count++;
      }

  return (count);
}

// ---------------------------------------------------------------------
// Selects all units owned by the player of a certain propulsion type.
// On Screen toggle.
uint32_t selSelectAllSameProp(uint32_t player, PROPULSION_TYPE propType, bool bOnScreen)
{
  PROPULSION_STATS* psPropStats;
  uint32_t count;

  selDroidDeselect(player);
  /* Go thru' them all */
  count = 0;
  for (DROID* psDroid : apsDroidLists[player])
    /* Is on screen important */
    if (bOnScreen ? droidOnScreen(psDroid, 0) : true)
    {
      /* Get the propulsion type */
      psPropStats = &asPropulsionStats[psDroid->asBits[COMP_PROPULSION].nStat];
            /* Same as that asked for - don't want Transporters*/
      if (psPropStats->propulsionType == propType && psDroid->droidType != DROID_TRANSPORTER)
      {
        psDroid->selected = true;
        count++;
      }
    }

  return (selNumSelected(player));
}

// ---------------------------------------------------------------------
// Selects all units owned by the player that have a weapon. On screen
// toggle.
uint32_t selSelectAllCombat(uint32_t player, bool bOnScreen)
{
  uint32_t count;

  selDroidDeselect(player);
  count = 0;
  for (DROID* psDroid : apsDroidLists[player])
    /* Does it have a weapon? */
    //if(psDroid->numWeaps)
    if (psDroid->asWeaps[0].nStat > 0)
      /* Is on screen relevant? */
      if (bOnScreen ? droidOnScreen(psDroid, 0) : true)
        //we don't want to get the Transporter
        if (psDroid->droidType != DROID_TRANSPORTER)
        {
          psDroid->selected = true;
          count ++;
        }
  return (count);
}

// ---------------------------------------------------------------------
// Selects all damaged units - on screen toggle.
uint32_t selSelectAllDamaged(uint32_t player, bool bOnScreen)
{
  uint32_t damage;
  uint32_t count;

  selDroidDeselect(player);
  count = 0;
  for (DROID* psDroid : apsDroidLists[player])
  {
    /* Get present percent of damage level */
    damage = PERCENT(psDroid->body, psDroid->originalBody);

    /* Less than threshold? */
    if (damage < REPAIRLEV_LOW)
      /* Is on screen relevant? */
      if (bOnScreen ? droidOnScreen(psDroid, 0) : true)
        //we don't want to get the Transporter
        if (psDroid->droidType != DROID_TRANSPORTER)
        {
          //    					psDroid->selected = TRUE;
          SelectDroid(psDroid);
          count ++;
        }
  }
  return (count);
}

// ---------------------------------------------------------------------
// Deselects all units for the player
uint32_t selDroidDeselect(uint32_t player)
{
  uint32_t count;

  count = 0;
  for (DROID* psDroid : apsDroidLists[player])
  {
    if (psDroid->selected)
      count++;
    //			psDroid->selected = FALSE;
    DeSelectDroid(psDroid);
  }
  return (count);
}

// ---------------------------------------------------------------------
// Lets you know how many are selected for a given player
uint32_t selNumSelected(uint32_t player)
{
  uint32_t count;

  count = 0;
  for (DROID* psDroid : apsDroidLists[player])
    if (psDroid->selected)
      count++;
  return (count);
}

// ---------------------------------------------------------------------
// Selects all units the same as the one(s) selected
uint32_t selSelectAllSame(uint32_t player, bool bOnScreen)
{

  uint32_t count;

  count = 0;
  for (DROID* psDroid : apsDroidLists[player])
    if (psDroid->selected)
      count += selNameSelect(psDroid->aName, player, bOnScreen);
  return (selNumSelected(player));
}

// ---------------------------------------------------------------------
// sub-function - selects all units with same name as one passed in
uint32_t selNameSelect(char* droidName, uint32_t player, bool bOnScreen)
{
  uint32_t count;

  count = 0;
  for (DROID* psDroid : apsDroidLists[player])
    if (!psDroid->selected)
      if (bOnScreen ? droidOnScreen(psDroid, 0) : true)
        if (!strcmp(droidName, psDroid->aName))
        {
          //						psDroid->selected = TRUE;
          SelectDroid(psDroid);
          count++;
        }
  if (count)
    return (count + 1);
  return (count);
}
// ffs am
// ---------------------------------------------------------------------
void selNextSpecifiedUnit(uint32_t unitType)
{
  DROID* psResult;
  DROID* psFirst;
  bool bLaterInList, bMatch;

  psFirst = nullptr;
  psResult = nullptr;
  bLaterInList = false;
  for (DROID* psCurr : apsDroidLists[selectedPlayer])
  {
    if (psResult)
      break;
    //if( psCurr->droidType == (SDWORD)unitType )
    //exceptions - as always...
    bMatch = false;
    if (unitType == DROID_CONSTRUCT)
    {
      if (psCurr->droidType == DROID_CONSTRUCT || psCurr->droidType == DROID_CYBORG_CONSTRUCT)
        bMatch = true;
    }
    else if (unitType == DROID_REPAIR)
    {
      if (psCurr->droidType == DROID_REPAIR || psCurr->droidType == DROID_CYBORG_REPAIR)
        bMatch = true;
    }
    else if (psCurr->droidType == static_cast<int32_t>(unitType))
      bMatch = true;
    if (bMatch)
    {
      /* Always store away the first one we find */
      if (!psFirst)
        psFirst = psCurr;

      if (psCurr == psOldRD)
        bLaterInList = true;

      /* Nothing previously found... */
      if (!psOldRD)
        psResult = psCurr;

        /* Only select is this isn't the old one and it's further on in list */
      else if (psCurr != psOldRD && bLaterInList)
        psResult = psCurr;
    }
  }

  /* Did we get one? */
  if (!psResult)
    /* was there at least one - the first one? Resetting */
    if (psFirst)
      psResult = psFirst;

  if (psResult && !psResult->died)
  {
    selDroidDeselect(selectedPlayer);
    //		psResult->selected = TRUE;
    SelectDroid(psResult);
    if (getWarCamStatus())
    {
      camToggleStatus();			 // messy - fix this
      //		setViewPos(psCentreDroid->x>>TILE_SHIFT,psCentreDroid->y>>TILE_SHIFT);
      processWarCam(); //odd, but necessary
      camToggleStatus();				// messy - FIXME
    }
    else if (!getWarCamStatus())
      //				camToggleStatus();
      /* Centre display on him if warcam isn't active */
      setViewPos(psResult->x >> TILE_SHIFT, psResult->y >> TILE_SHIFT,true);
    psOldRD = psResult;
  }
  else
    switch (unitType)
    {
      case DROID_REPAIR:
        addConsoleMessage(strresGetString(psStringRes, STR_GAM_REPNOTFOUND), LEFT_JUSTIFY);
        break;
      case DROID_CONSTRUCT:
        addConsoleMessage(strresGetString(psStringRes, STR_GAM_CONNOTFOUND), LEFT_JUSTIFY);
        break;
      case DROID_SENSOR:
        addConsoleMessage(strresGetString(psStringRes, STR_GAM_SENNOTFOUND), LEFT_JUSTIFY);
        break;
      case DROID_COMMAND:
        addConsoleMessage(strresGetString(psStringRes, STR_GAM_COMNOTFOUND), LEFT_JUSTIFY);
        break;
    }
}
#if 0
// ---------------------------------------------------------------------
void	selNextRepairUnit( void )
{
DROID	*psResult;
DROID	*psFirst;
bool	bLaterInList;

	psFirst = NULL;
	psResult = NULL;
	bLaterInList = false;
	for(DROID* psCurr : apsDroidLists[selectedPlayer])
	{
		if(psResult)
			break;
		if( psCurr->droidType == DROID_REPAIR ||
            psCurr->droidType == DROID_CYBORG_REPAIR )
		{
			
		 	/* Always store away the first one we find */
			if(!psFirst)
			{
				psFirst = psCurr;
			}
		 
			if(psCurr == psOldRD)
			{
				bLaterInList = true;
			}

			/* Nothing previously found... */
			if(!psOldRD)
			{
				psResult = psCurr;
			}

			/* Only select is this isn't the old one and it's further on in list */
			else if(psCurr!=psOldRD && bLaterInList)
			{
				psResult = psCurr;
			} 	

		 }
	}

	/* Did we get one? */
	if(!psResult)
	{
		/* was there at least one - the first one? Resetting */
		if(psFirst)
		{
			psResult = psFirst;
		}
	}

	if(psResult && !psResult->died)
	{
	 	selDroidDeselect(selectedPlayer);
//		psResult->selected = TRUE;
		SelectDroid(psResult);
		if(getWarCamStatus())
		{
			camToggleStatus();			 // messy - fix this
	//		setViewPos(psCentreDroid->x>>TILE_SHIFT,psCentreDroid->y>>TILE_SHIFT);
			processWarCam(); //odd, but necessary
			camToggleStatus();				// messy - FIXME
		}
		else
			if(!getWarCamStatus())
			{
//				camToggleStatus();
				/* Centre display on him if warcam isn't active */
				setViewPos(psResult->x>>TILE_SHIFT,psResult->y>>TILE_SHIFT,true);
			}
		psOldRD = psResult;
	}
	else
	{
		addConsoleMessage(strresGetString(psStringRes,STR_GAM_REPNOTFOUND),LEFT_JUSTIFY);
	}
}
// ---------------------------------------------------------------------
#endif
// ---------------------------------------------------------------------
void selNextUnassignedUnit(void)
{
  DROID* psResult;
  DROID* psFirst;
  bool bLaterInList;

  psFirst = nullptr;
  psResult = nullptr;
  bLaterInList = false;
  for (DROID* psCurr : apsDroidLists[selectedPlayer])
  {
    if (psResult)
      break;
    /* Only look at unselected ones */
    if (psCurr->group == UINT8_MAX)
    {
      /* Keep a record of first one */
      if (!psFirst)
        psFirst = psCurr;

      if (psCurr == psOldNS)
        bLaterInList = true;

      /* First one...? */
      if (!psOldNS)
        psResult = psCurr;

        /* Dont choose same one again */
      else if (psCurr != psOldNS && bLaterInList)
        psResult = psCurr;
    }
  }

  /* If we didn't get one - then select first one */
  if (!psResult)
    if (psFirst)
      psResult = psFirst;

  if (psResult && !psResult->died)
  {
    selDroidDeselect(selectedPlayer);
    //		psResult->selected = TRUE;
    SelectDroid(psResult);
    if (getWarCamStatus())
    {
      camToggleStatus();			 // messy - fix this
      //		setViewPos(psCentreDroid->x>>TILE_SHIFT,psCentreDroid->y>>TILE_SHIFT);
      processWarCam(); //odd, but necessary
      camToggleStatus();				// messy - FIXME
    }
    else if (!getWarCamStatus())
      //				camToggleStatus();
      /* Centre display on him if warcam isn't active */
      setViewPos(psResult->x >> TILE_SHIFT, psResult->y >> TILE_SHIFT,true);
    psOldNS = psResult;
  }
  else
    addConsoleMessage(strresGetString(psStringRes, STR_GAM_REPNOTFOUND), LEFT_JUSTIFY);
}

// ---------------------------------------------------------------------
void selNextSpecifiedBuilding(uint32_t structType)
{
  STRUCTURE* psResult;
  STRUCTURE* psFirst;
  bool bLaterInList;

  /* Firstly, start coughing if the type is invalid */
  ASSERT_TEXT(structType>=REF_HQ && structType<=NUM_DIFF_BUILDINGS, "Invalid structure type in selNextSpecifiedBuilding");

  psFirst = nullptr;
  psResult = nullptr;
  bLaterInList = false;
  for (STRUCTURE* psCurr : apsStructLists[selectedPlayer])
  {
    if (psResult)
      break;
    if (psCurr->pStructureType->type == structType)
    {
      if (!psFirst)
        psFirst = psCurr;
      if (psCurr == psOldStruct)
        bLaterInList = true;
      if (!psOldStruct)
        psResult = psCurr;
      else if (psCurr != psOldStruct && bLaterInList)
        psResult = psCurr;
    }
  }

  if (!psResult)
    if (psFirst)
      psResult = psFirst;

  if (psResult && !psResult->died)
  {
    if (getWarCamStatus())
      camToggleStatus();
    setViewPos(psResult->x >> TILE_SHIFT, psResult->y >> TILE_SHIFT,false);
    psOldStruct = psResult;
  }
  else
  // Can't find required building
    addConsoleMessage("Cannot find required building!", LEFT_JUSTIFY);
}

// ---------------------------------------------------------------------

// see if a commander is the n'th command droid
bool droidIsCommanderNum(DROID* psDroid, int32_t n)
{
  int32_t numLess;

  if (psDroid->droidType != DROID_COMMAND)
    return false;

  numLess = 0;
  for (DROID* psCurr : apsDroidLists[psDroid->player])
    if ((psCurr->droidType == DROID_COMMAND) && (psCurr->id < psDroid->id))
      numLess += 1;

  if (numLess == (n - 1))
    return true;

  return false;
}

// select the n'th command droid
void selCommander(int32_t n)
{
  for (DROID* psCurr : apsDroidLists[selectedPlayer])
    if (droidIsCommanderNum(psCurr, n))
    {
      if (!psCurr->selected)
      {
        clearSelection();
        psCurr->selected = true;
      }
      else
      {
        clearSelection();
        psCurr->selected = true;

        // this horrible bit of code is taken from activateGroupAndMove
        // and sets the camera position to that of the commander
        if (getWarCamStatus())
        {
          camToggleStatus();			 // messy - fix this
          processWarCam(); //odd, but necessary
          camToggleStatus();				// messy - FIXME
        }
        else if (!getWarCamStatus())
          /* Centre display on him if warcam isn't active */
          setViewPos(psCurr->x >> TILE_SHIFT, psCurr->y >> TILE_SHIFT,true);
      }
      setSelectedCommander(static_cast<uint32_t>(n));
      return;
    }
}

// ---------------------------------------------------------------------

