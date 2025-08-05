#include "pch.h"
#include "ScriptExtern.h"
#include "Display.h"
#include "GTime.h"
#include "HCI.h"
#include "Map.h"
#include "Script.h"
#include "ScriptTabs.h"
#include "Stack.h"
#include "WinMain.h"
#include "multiplay.h"
#include "rendfunc.h"

// current game level
SDWORD scrGameLevel = 0;

// whether the tutorial is active
BOOL bInTutorial = FALSE;

// whether any additional special case victory/failure conditions have been met
BOOL bExtraVictoryFlag = FALSE;
BOOL bExtraFailFlag = FALSE;

#ifdef _WIN32

// whether or not to track the player's transporter as it comes
// into an offworld mission.
BOOL bTrackTransporter = FALSE;
// whether or not we're running on the PSX.
BOOL bIsPSX = FALSE;

#else

// whether or not to track the player's transporter as it comes
// into an offworld mission.
BOOL		bTrackTransporter = TRUE;
// whether or not we're running on the PSX.
BOOL		bIsPSX = TRUE;

#endif

// reset the script externals for a new level
void scrExternReset(void)
{
  scrGameLevel = 0;
  bInTutorial = FALSE;
  bExtraVictoryFlag = FALSE;
  bExtraFailFlag = FALSE;
}

// General function to get some basic game values
BOOL scrGenExternGet(const UDWORD index)
{
  INTERP_TYPE type;
  SDWORD val;

  switch (index)
  {
    case EXTID_TRACKTRANSPORTER:
      type = VAL_BOOL;
      val = bTrackTransporter;
      break;
    case EXTID_ISPSX:
      type = VAL_BOOL;
      val = bIsPSX;
      break;
    case EXTID_MAPWIDTH:
      type = VAL_INT;
      val = mapWidth;
      break;
    case EXTID_MAPHEIGHT:
      type = VAL_INT;
      val = mapHeight;
      break;
    case EXTID_GAMEINIT:
      type = VAL_BOOL;
      val = gameInitialised;
      break;
    case EXTID_SELECTEDPLAYER:
      type = VAL_INT;
      val = selectedPlayer;
      break;
    case EXTID_GAMELEVEL:
      type = VAL_INT;
      val = scrGameLevel;
      break;
    case EXTID_GAMETIME:
      type = VAL_INT;
      val = (SDWORD)(gameTime / SCR_TICKRATE);
      break;
    case EXTID_TUTORIAL:
      type = VAL_BOOL;
      val = bInTutorial;
      break;
    case EXTID_CURSOR:
      type = VAL_INT;
      val = iV_GetMouseFrame();	 
      break;
    case EXTID_INTMODE:
      type = VAL_INT;
      val = intMode;
      break;

    case EXTID_TARGETTYPE:
      type = VAL_INT;
      val = getTargetType();
      break;
    case EXTID_EXTRAVICTORYFLAG:
      type = VAL_BOOL;
      val = bExtraVictoryFlag;
      break;
    case EXTID_EXTRAFAILFLAG:
      type = VAL_BOOL;
      val = bExtraFailFlag;
      break;

#ifdef _WIN32
    case EXTID_MULTIGAMETYPE:		// multiplayer variable..
      type = VAL_INT;
      val = game.type;
      break;
    case EXTID_MULTIGAMEHUMANMAX:		// multiplayer variable..
      type = VAL_INT;
      val = game.maxPlayers;
      break;
    case EXTID_MULTIGAMEBASETYPE:
      type = VAL_INT;
      val = game.base;
      break;
#endif
    default:
      Fatal("scrGenExternGet: unknown variable index");
      return FALSE;
      break;
  }

  if (!stackPushResult(type, val))
    return FALSE;

  return TRUE;
}

// General function to set some basic game values
BOOL scrGenExternSet(const UDWORD index)
{
  INTERP_VAL sVal;

  // Get the value and store it in type,val
  if (!stackPop(&sVal))
    return FALSE;
  INTERP_TYPE type = sVal.type;
  SDWORD val = sVal.v.ival;

  switch (index)
  {
    case EXTID_GAMELEVEL:
      if (type != VAL_INT)
      {
        ASSERT_TEXT(FALSE, "invalid type for gameLevel");
        return FALSE;
      }
      scrGameLevel = val;
      break;
    case EXTID_TUTORIAL:
      if (type != VAL_BOOL)
      {
        ASSERT_TEXT(FALSE, "invalid type for inTutorial");
        return FALSE;
      }
      bInTutorial = val;
      break;
    case EXTID_EXTRAVICTORYFLAG:
      if (type != VAL_BOOL)
      {
        ASSERT_TEXT(FALSE, "invalid type for extraVictoryFlag");
        return FALSE;
      }
      bExtraVictoryFlag = val;
      break;
    case EXTID_EXTRAFAILFLAG:
      if (type != VAL_BOOL)
      {
        ASSERT_TEXT(FALSE, "invalid type for extraFailFlag");
        return FALSE;
      }
      bExtraFailFlag = val;
      break;
    default:
      Fatal("scrGenExternSet: unknown variable index");
      return FALSE;
      break;
  }

  return TRUE;
}
