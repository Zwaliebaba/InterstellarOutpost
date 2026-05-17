#include "pch.h"
#include "ScriptExtern.h"
#include "Display.h"
#include "GTime.h"
#include "HCI.h"
#include "Map.h"
#include "multiplay.h"
#include "rendfunc.h"
#include "Script.h"
#include "ScriptTabs.h"
#include "Stack.h"
#include "WinMain.h"

// current game level
int32_t scrGameLevel = 0;

// whether the tutorial is active
bool bInTutorial = false;

// whether any additional special case victory/failure conditions have been met
bool bExtraVictoryFlag = false;
bool bExtraFailFlag = false;

// whether or not to track the player's transporter as it comes
// into an offworld mission.
bool bTrackTransporter = false;
// whether or not we're running on the PSX.
bool bIsPSX = false;

// reset the script externals for a new level
void scrExternReset(void)
{
  scrGameLevel = 0;
  bInTutorial = false;
  bExtraVictoryFlag = false;
  bExtraFailFlag = false;
}

// General function to get some basic game values
bool scrGenExternGet(uint32_t index)
{
  INTERP_TYPE type;
  int32_t val;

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
      val = gameInitialized;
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
      val = static_cast<int32_t>(gameTime / SCR_TICKRATE);
      break;
    case EXTID_TUTORIAL:
      type = VAL_BOOL;
      val = bInTutorial;
      break;
    case EXTID_CURSOR:
      type = VAL_INT;
      val = 0;              // not being used anymore
      __debugbreak();       // break, need to remove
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
    default: Fatal("scrGenExternGet: unknown variable index");
      return false;
      break;
  }

  if (!stackPushResult(type, val))
    return false;

  return true;
}

// General function to set some basic game values
bool scrGenExternSet(uint32_t index)
{
  INTERP_VAL sVal;

  // Get the value and store it in type,val
  if (!stackPop(&sVal))
    return false;

  INTERP_TYPE type = sVal.type;
  int32_t val = sVal.v.ival;

  switch (index)
  {
    case EXTID_GAMELEVEL:
      if (type != VAL_INT)
      {
        ASSERT_TEXT(false,"invalid type for gameLevel");
        return false;
      }
      scrGameLevel = val;
      break;
    case EXTID_TUTORIAL:
      if (type != VAL_BOOL)
      {
        ASSERT_TEXT(false,"invalid type for inTutorial");
        return false;
      }
      bInTutorial = val;
      break;
    case EXTID_EXTRAVICTORYFLAG:
      if (type != VAL_BOOL)
      {
        ASSERT_TEXT(false,"invalid type for extraVictoryFlag");
        return false;
      }
      bExtraVictoryFlag = val;
      break;
    case EXTID_EXTRAFAILFLAG:
      if (type != VAL_BOOL)
      {
        ASSERT_TEXT(false,"invalid type for extraFailFlag");
        return false;
      }
      bExtraFailFlag = val;
      break;
    default: Fatal("scrGenExternSet: unknown variable index");
      return false;
      break;
  }

  return true;
}
