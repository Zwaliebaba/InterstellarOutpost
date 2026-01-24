#include "pch.h"
#include "Component.h"
#include "Console.h"
#include "Data.h"
#include "Droid.h"
#include "DroidDef.h"
#include "HCI.h"
#include "IntImage.h"
#include "Map.h"
#include "NetPlayStub.h"
#include "ObjMem.h"
#include "Script.h"
#include "ScriptTabs.h"
#include "Text.h"
#include "TextDraw.h"
#include "LegacyAudio.h"
#include "audio_id.h"
#include "multiint.h"
#include "multijoin.h"
#include "multiplay.h"
#include "multirecv.h"
#include "multistat.h"

// ////////////////////////////////////////////////////////////////////////////
// External Variables
extern BOOL bHosted;
extern BOOL multiRequestUp;
// ////////////////////////////////////////////////////////////////////////////
//external functions

// ////////////////////////////////////////////////////////////////////////////
// Local Functions
BOOL sendVersionCheck();
BOOL recvVersionCheck(NETMSG* pMsg);
BOOL intDisplayMultiJoiningStatus(uint8_t joinCount);
void clearPlayer(UDWORD player, BOOL quietly, BOOL removeOil);// what to do when a arena player leaves.
BOOL MultiPlayerLeave(DPID dp);								// remote player has left.
BOOL MultiPlayerJoin(DPID dp);								// remote player has just joined.
void setupNewPlayer(DPID dpid, UDWORD player);				// stuff to do when player joins.	
void resetMultiVisibility(UDWORD player);

// ////////////////////////////////////////////////////////////////////////////
// Version Check

BOOL sendVersionCheck()
{
  NETMSG msg;

  msg.size = 0;

  NetAdd(msg, 0, selectedPlayer);
  NetAdd(msg, 1, cheatHash);
  msg.size = sizeof(cheatHash) + 1;
  msg.type = NET_VERSION;

  return NETbcast(&msg,TRUE);
}

BOOL recvVersionCheck(NETMSG* pMsg)
{
  UDWORD extCheat[CHEAT_MAXCHEAT];
  uint8_t pl;
  CHAR sTmp[128];
  NetGet(pMsg, 1, extCheat);

  if (memcmp(extCheat, cheatHash, CHEAT_MAXCHEAT * 4) != 0)
    goto FAILURE;
  return TRUE;

FAILURE:

  // what should we do now ?
  NetGet(pMsg, 0, pl);

  //	DBERROR(("%s has different data to you CHEATING?"));

  sprintf(sTmp, "%s has different data. CHEATING or wrong version", getPlayerName(pl));
  addConsoleMessage(sTmp, DEFAULT_JUSTIFY);
  sendTextMessage(sTmp,TRUE);

  if (NetPlay.bHost)
    kickPlayer(player2dpid[pl]);
  //	setPlayerHasLost(TRUE);
  return TRUE;
}

// Wait For Players

BOOL intDisplayMultiJoiningStatus(uint8_t joinCount)
{
  UDWORD x, y, w, h;
  CHAR sTmp[6];

  w = RET_FORMWIDTH;
  h = RET_FORMHEIGHT;
  x = RET_X;
  y = RET_Y;

  //	cameraToHome(selectedPlayer);				// home the camera to the player.
  RenderWindowFrame(&FrameNormal, x, y, w, h);		// draw a wee blu box.

  // display how far done..
  pie_DrawText(strresGetString(psStringRes, STR_GAM_JOINING),
               x + (w / 2) - (iV_GetTextWidth(strresGetString(psStringRes, STR_GAM_JOINING)) / 2), y + (h / 2) - 8);
  sprintf(sTmp, "%d%%", PERCENT((NetPlay.playercount-joinCount), NetPlay.playercount));
  pie_DrawText(sTmp, x + (w / 2) - 10, y + (h / 2) + 10);

  return TRUE;
}

// when a remote player leaves an arena game do this!
void clearPlayer(UDWORD player, BOOL quietly, BOOL removeOil)
{
  UDWORD i;
  BOOL bTemp;
  STRUCTURE *psStruct, *psNext;

  player2dpid[player] = 0;					// remove player, make computer controlled
  ingame.JoiningInProgress[player] = FALSE;	// if they never joined, reset the flag

  for (i = 0; i < MAX_PLAYERS; i++)				// remove alliances
  {
    alliances[player][i] = ALLIANCE_BROKEN;
    alliances[i][player] = ALLIANCE_BROKEN;
  }

  while (apsDroidLists[player])				// delete all droids
  {
    if (quietly)
      killDroid(apsDroidLists[player]);
    else
      destroyDroid(apsDroidLists[player]);
  }

  psStruct = apsStructLists[player];
  while (psStruct)				// delete all structs
  {
    psNext = psStruct->psNext;
    bTemp = FALSE;

    if (removeOil)
    {
      if (psStruct->pStructureType->type == REF_RESOURCE_EXTRACTOR)
        bTemp = TRUE;
    }

    if (quietly)
      removeStruct(psStruct, TRUE);
    else
    {
      if ((psStruct->pStructureType->type != REF_WALL && psStruct->pStructureType->type != REF_WALLCORNER))
        destroyStruct(psStruct);
    }

    if (bTemp)
    {
      if (apsFeatureLists[0]->psStats->subType == FEAT_OIL_RESOURCE)
        removeFeature(apsFeatureLists[0]);
    }
    psStruct = psNext;
  }
}

// Reset visibilty, so a new player can't see the old stuff!!
void resetMultiVisibility(UDWORD player)
{
  UDWORD owned;
  DROID* pDroid;
  STRUCTURE* pStruct;

  for (owned = 0; owned < MAX_PLAYERS; owned++)		// for each player
  {
    if (owned != player)								// done reset own stuff..
    {
      //droids
      for (pDroid = apsDroidLists[owned]; pDroid; pDroid = pDroid->psNext)
        pDroid->visible[player] = FALSE;

      //structures
      for (pStruct = apsStructLists[owned]; pStruct; pStruct = pStruct->psNext)
        pStruct->visible[player] = FALSE;
    }
  }
}

// A remote player has left the game
BOOL MultiPlayerLeave(DPID dp)
{
  UDWORD i = 0;
  char buf[255];

  while ((player2dpid[i] != dp) && (i < MAX_PLAYERS))
    i++;	// find out which!

  if (i != MAX_PLAYERS)									// player not already removed
  {
    NETlogEntry("Player Unexpectedly leaving, came from directplay...", 0, dp);

    sprintf(buf, strresGetString(psStringRes, STR_MUL_LEAVE), getPlayerName(i));

    turnOffMultiMsg(TRUE);
    clearPlayer(i,FALSE,FALSE);
    game.skDiff[i] = 10;

    turnOffMultiMsg(FALSE);

    addConsoleMessage(buf, DEFAULT_JUSTIFY);

    if (widgGetFromID(psWScreen,IDRET_FORM))
      audio_QueueTrack(ID_CLAN_EXIT);
  }

  NETplayerInfo(nullptr);									// update the player info stuff		

  // fire script callback to reassign skirmish players.
  eventFireCallbackTrigger(static_cast<TRIGGER_TYPE>(CALL_PLAYERLEFT));

  return TRUE;
}

// A Remote Player has joined the game.
BOOL MultiPlayerJoin(DPID dpid)
{
  UDWORD i;

  if (widgGetFromID(psWScreen,IDRET_FORM))	// if ingame.
    audio_QueueTrack(ID_CLAN_ENTER);

  if (widgGetFromID(psWScreen,MULTIOP_PLAYERS))	// if in multimenu.
  {
    if (!multiRequestUp && (bHosted || (ingame.localJoiningInProgress && !NetPlay.bLobbyLaunched) || (NetPlay.bLobbyLaunched &&
      ingame.localOptionsReceived)))
      addPlayerBox(TRUE);				// update the player box.
  }

  if (NetPlay.bHost)		// host responsible for welcoming this player.
  {
    // if we've already received a request from this player don't reallocate.
    for (i = 0; (i < MAX_PLAYERS); i++)
    {
      if ((player2dpid[i] == dpid) && ingame.JoiningInProgress[i])
        return TRUE;
    }
    ASSERT_TEXT(NetPlay.playercount<=MAX_PLAYERS, "Too many players!");

    // setup data for this player, then broadcast it to the other players.
    do
    {											// randomly allocate a player to this new machine.
      i = rand() % game.maxPlayers;
    }
    while (player2dpid[i] != 0);

    setPlayerColour(i,MAX_PLAYERS);				// force a colourchoice
    chooseColour(i);							// pick an unused colour.

    setupNewPlayer(dpid, i);						// setup all the guff for that player.
    if (!NetPlay.bLobbyLaunched || (NetPlay.bLobbyLaunched && bHosted))
      sendOptions(dpid, i);

    // if skirmish and game full, then kick... 
    if (game.type == SKIRMISH && NetPlay.playercount >= game.maxPlayers)
      kickPlayer(dpid);
  }
  return TRUE;
}

// ////////////////////////////////////////////////////////////////////////////
// Setup Stuff for a new player.
void setupNewPlayer(DPID dpid, UDWORD player)
{
  UDWORD i;//,col;
  char buf[255];

  player2dpid[player] = dpid;							// assign them a player too.
  ingame.PingTimes[player] = 0;						// reset ping time
  ingame.JoiningInProgress[player] = TRUE;			// note that player is now joining.

  //	if (game.type == DMATCH)
  //	{
  //		// set the power level for that player..	
  //		setPower(player, game.power);
  //	}

  for (i = 0; i < MAX_PLAYERS; i++)							// set all alliances to broken.
  {
    alliances[selectedPlayer][i] = ALLIANCE_BROKEN;
    alliances[i][selectedPlayer] = ALLIANCE_BROKEN;
  }

  resetMultiVisibility(player);						// set visibility flags.
  NETplayerInfo(nullptr);								// update the net info stuff

  setMultiStats(player2dpid[player], getMultiStats(player,FALSE),TRUE);  // get the players score from the ether.

  sprintf(buf, strresGetString(psStringRes, STR_MUL_JOINING), getPlayerName(player));
  addConsoleMessage(buf, DEFAULT_JUSTIFY);
}

// ////////////////////////////////////////////////////////////////////////////
// reduce the amount of oil that can be extracted.
void modifyResources(POWER_GEN_FUNCTION* psFunction)
{
  switch (game.power)
  {
    case LEV_LOW:
      psFunction->powerMultiplier = psFunction->powerMultiplier * 3 / 4;	// careful with the brackets! (do mul before div)
      break;
    case LEV_MED:
      psFunction->powerMultiplier = psFunction->powerMultiplier * 1;
      break;
    case LEV_HI:
      psFunction->powerMultiplier = psFunction->powerMultiplier * 5 / 4;
      break;
    default:
      break;
  }
}
