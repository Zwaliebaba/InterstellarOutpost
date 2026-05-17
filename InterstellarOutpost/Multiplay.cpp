#include "pch.h"
#include "multiplay.h"
#include "LegacyAudio.h"
#include "audio_id.h"
#include "cmddroid.h"
#include "component.h"
#include "console.h"
#include "Display3D.h"
#include "effects.h"
#include "frontend.h"
#include "gtime.h"
#include "HCI.h"
#include "keybind.h"
#include "Map.h"
#include "multigifts.h"
#include "multijoin.h"
#include "multirecv.h"
#include "NetPlayStub.h"
#include "power.h"
#include "Research.h"
#include "Selection.h"
#include "Stats.h"
#include "text.h"
#include "warcam.h"
#include "wrappers.h"

// globals.
bool bMultiPlayer = false;	// true when more than 1 player.
char sForceName[256] = "Default";
DPID player2dpid[MAX_PLAYERS] = {0, 0, 0, 0, 0, 0, 0, 0};		//stores dpids of each player. FILTHY HACK (ASSUMES 8playerS)
//UDWORD						arenaPlayersReceived=0;
bool openchannels[MAX_PLAYERS] = {true};
uint8_t bDisplayMultiJoiningStatus;

GAMESPY gameSpy;

MULTIPLAYERGAME game;									//info to describe game.
MULTIPLAYERINGAME ingame;

char tempString[12];

// Remote Prototypes
extern bool MultiPlayValidTemplate(DROID_TEMPLATE* psTempl);	// for templates.

extern RESEARCH* asResearch;							//list of possible research items.
extern PLAYER_RESEARCH* asPlayerResList[MAX_PLAYERS];

// Local Prototypes

bool turnOffMultiMsg(bool bDoit);

bool multiPlayerLoop(void);
bool IdToDroid(uint32_t id, uint32_t player, DROID** psDroid);
STRUCTURE* IdToStruct(uint32_t id, uint32_t player);
BASE_OBJECT* IdToPointer(uint32_t id, uint32_t player);
FEATURE* IdToFeature(uint32_t id, uint32_t player);
DROID_TEMPLATE* IdToTemplate(uint32_t tempId, uint32_t player);
DROID_TEMPLATE* NameToTemplate(CHAR* sName, uint32_t player);

char* getPlayerName(uint32_t player);
bool isHumanPlayer(uint32_t player);				// determine if human
bool myResponsibility(uint32_t player);				// this pc has comms responsibility 
bool responsibleFor(uint32_t player, uint32_t player2);	// has player responsibility for player2
uint32_t whosResponsible(uint32_t player);				// returns player responsible for 'player'
iVector cameraToHome(uint32_t player, bool scroll);
bool DirectPlaySystemMessageHandler(LPVOID msg);			// interpret DP messages
bool recvMessage(void);							// process an incoming message
bool SendResearch(uint8_t player, uint32_t index);	// send/recv Research issues
bool recvResearch(NETMSG* pMsg);
bool sendTextMessage(char* pStr, bool bcast);		// send/recv a text message
bool recvTextMessage(NETMSG* pMsg);
bool sendTemplate(DROID_TEMPLATE* t);			// send/recv Template information
bool recvTemplate(NETMSG* pMsg);
bool SendDestroyTemplate(DROID_TEMPLATE* t);			// send/recv Template destruction info
bool recvDestroyTemplate(NETMSG* pMsg);
bool SendDestroyFeature(FEATURE* pF);					// send a destruct feature message.
bool recvDestroyFeature(NETMSG* m);					// process a destroy feature msg.
bool sendDestroyExtra(BASE_OBJECT* psKilled, BASE_OBJECT* psKiller);
bool recvDestroyExtra(NETMSG* pMsg);
bool recvAudioMsg(NETMSG* pMsg);

bool recvMapFileRequested(NETMSG* pMsg);
bool recvMapFileData(NETMSG* pMsg);

// temporarily disable multiplayer mode.
bool turnOffMultiMsg(bool bDoit)
{
  static bool bTemp;

  if (bDoit)	// turn off msgs.
  {
    if (bTemp == true)
      DebugTrace("\nturnoffmultimsg: multiple calls to turn off msging. \n");
    if (bMultiPlayer)
    {
      bMultiPlayer = false;
      bTemp = true;
    }
  }
  else	// turn on msgs.
  {
    if (bTemp)
    {
      bMultiPlayer = true;
      bTemp = false;
    }
  }
  return true;
}

// throw a pary when you win!
bool multiplayerWinSequence(bool firstCall)
{
  static iVector pos;
  iVector pos2;
  static uint32_t last = 0;
  FRACT fraction;
  FRACT rotAmount;

  if (firstCall)
  {
    pos = cameraToHome(selectedPlayer, true);			// pan the camera to home if not already doing so
    last = 0;

    // stop all research
    CancelAllResearch(selectedPlayer);

    // stop all manufacture.
    for (STRUCTURE* psStruct : apsStructLists[selectedPlayer])
      if (StructIsFactory(psStruct))
        if (((FACTORY*)psStruct->pFunctionality)->psSubject)//check if active
          cancelProduction(psStruct);
  }

  // rotate world
  if (!getWarCamStatus())
  {
    fraction = MAKEFRACT(frameTime) / GAME_TICKS_PER_SEC;
    rotAmount = fraction * MAP_SPIN_RATE / 12;
    g_player.r.y += MAKEINT(rotAmount);
  }

  if (last > gameTime)
    last = 0;
  if ((gameTime - last) < 500)							// only  if not done recently.
    return true;
  last = gameTime;

  if (rand() % 3 == 0)
  {
    pos2 = pos;
    pos2.x += (rand() % (8 << TILE_SHIFT)) - (4 << TILE_SHIFT);
    pos2.z += (rand() % (8 << TILE_SHIFT)) - (4 << TILE_SHIFT);
    if (pos2.x < 0)
      pos2.x = 128;
    if (pos2.x > mapWidth << TILE_SHIFT)
      pos2.x = mapWidth << TILE_SHIFT;
    if (pos2.z < 0)
      pos2.z = 128;
    if (pos2.z > mapHeight << TILE_SHIFT)
      pos2.z = mapHeight << TILE_SHIFT;

    addEffect(&pos2, EFFECT_FIREWORK, FIREWORK_TYPE_LAUNCHER, false, nullptr, 0);	// throw up some fire works.
  }

  // show the score..

  return true;
}

// MultiPlayer main game loop code.
bool multiPlayerLoop(void)
{
  uint32_t i;
  uint8_t joinCount;

  sendCheck();						// send some checking info if possible	
  processMultiPlayerArtifacts();		// process artifacts

  //	if( (game.type == DMATCH) && !ingame.localJoiningInProgress)
  //	{
  //		deathmatchCheck();
  //	}

  //	if (game.type != DMATCH)
  //	{	
  joinCount = 0;
  for (i = 0; i < MAX_PLAYERS; i++)
    if (isHumanPlayer(i) && ingame.JoiningInProgress[i])
      joinCount++;
  if (joinCount)
  {
    setWidgetsStatus(false);
    bDisplayMultiJoiningStatus = joinCount;	// someone is still joining! say So

    // deselect anything selected.
    selDroidDeselect(selectedPlayer);

    if (keyPressed(KEY_ESC))// check for cancel
    {
      bDisplayMultiJoiningStatus = 0;
      setWidgetsStatus(true);
      setPlayerHasLost(true);
    }
  }
  else		//everyone is in the game now!
  {
    if (bDisplayMultiJoiningStatus)
    {
      sendVersionCheck();
      bDisplayMultiJoiningStatus = 0;
      setWidgetsStatus(true);
    }
  }
  //	}

  // process network audio
  if (game.bytesPerSec == IPXBYTESPERSEC)
    NETprocessAudioCapture();		// manage the capture buffer

  recvMessage();						// get queued messages

  // if player has won then process the win effects...
  if (testPlayerHasWon())
    multiplayerWinSequence(false);
  return true;
}

// quikie functions.

// to get droids ...
bool IdToDroid(uint32_t id, uint32_t player, DROID** psDroid)
{
  uint32_t i;

  if (player == ANYPLAYER)
  {
    for (i = 0; i < MAX_PLAYERS; i++)			// find the droid to order form them all
    {
      for (DROID* dIter : apsDroidLists[i])
        if (dIter->id == id)
        {
          *psDroid = dIter;
          return true;
        }
    }
    return false;
  } 									// find the droid, given player
  for (DROID* dIter : apsDroidLists[player])
    if (dIter->id == id)
    {
      *psDroid = dIter;
      return true;
    }
  return false;
}

// find a structure
STRUCTURE* IdToStruct(uint32_t id, uint32_t player)
{
  uint32_t i;

  if (player == ANYPLAYER)
    for (i = 0; i < MAX_PLAYERS; i++)
    {
      for (STRUCTURE* psStr : apsStructLists[i])
        if (psStr->id == id)
          return psStr;
    }
  else
    for (STRUCTURE* psStr : apsStructLists[player])
      if (psStr->id == id)
        return psStr;
  return nullptr;
}

// find a feature
FEATURE* IdToFeature(uint32_t id, uint32_t player)
{
  uint32_t i;

  if (player == ANYPLAYER)
    for (i = 0; i < MAX_PLAYERS; i++)
    {
      for (FEATURE* psF : apsFeatureLists[i])
        if (psF->id == id)
          return psF;
    }
  else
    for (FEATURE* psF : apsFeatureLists[player])
      if (psF->id == id)
        return psF;
  return nullptr;
}

DROID_TEMPLATE* IdToTemplate(uint32_t tempId, uint32_t player)
{
  DROID_TEMPLATE* psTempl = nullptr;
  uint32_t i;
  if (player != ANYPLAYER)
    for (psTempl = apsDroidTemplates[player];			// follow templates
         (psTempl && (psTempl->multiPlayerID != tempId)); psTempl = psTempl->psNext);
  else
  {
    // REALLY DANGEROUS!!! ID's are NOT assumed to be unique for TEMPLATES.
    DebugTrace("Really Dodgy Check performed for a template");
    for (i = 0; i < MAX_PLAYERS; i++)
    {
      for (psTempl = apsDroidTemplates[i];			// follow templates
           (psTempl && (psTempl->multiPlayerID != tempId)); psTempl = psTempl->psNext);
      if (psTempl)
        return psTempl;
    }
  }
  return psTempl;
}

// the same as above, but only checks names in similarity.
DROID_TEMPLATE* NameToTemplate(CHAR* sName, uint32_t player)
{
  DROID_TEMPLATE* psTempl = nullptr;

  for (psTempl = apsDroidTemplates[player];			// follow templates
       (psTempl && (strcmp(psTempl->aName, sName) != 0)); psTempl = psTempl->psNext);

  return psTempl;
}

/////////////////////////////////////////////////////////////////////////////////
//  Returns a pointer to base object, given an id and optionally a player.
BASE_OBJECT* IdToPointer(uint32_t id, uint32_t player)
{
  DROID* pD;
  STRUCTURE* pS;
  FEATURE* pF;
  // droids.
  if (IdToDroid(id, player, &pD))
    return (BASE_OBJECT*)pD;

  // structures
  pS = IdToStruct(id, player);
  if (pS)
    return (BASE_OBJECT*)pS;

  // features 
  pF = IdToFeature(id, player);
  if (pF)
    return (BASE_OBJECT*)pF;

  return nullptr;
}

// return a players name.
char* getPlayerName(uint32_t player)
{
  uint32_t i;
  for (i = 0; i < MAX_PLAYERS; i++)
    if (player2dpid[player] == NetPlay.players[i].dpid)
    {
      if (strcmp(NetPlay.players[i].name, "") == 0)
      {
        // make up a name for this player.
        switch (getPlayerColour(player))
        {
          case 0:
            strcpy(tempString, strresGetString(psStringRes, STR_FE_GREEN));
            break;
          case 1:
            strcpy(tempString, strresGetString(psStringRes, STR_FE_ORANGE));
            break;
          case 2:
            strcpy(tempString, strresGetString(psStringRes, STR_FE_GREY));
            break;
          case 3:
            strcpy(tempString, strresGetString(psStringRes, STR_FE_BLACK));
            break;
          case 4:
            strcpy(tempString, strresGetString(psStringRes, STR_FE_RED));
            break;
          case 5:
            strcpy(tempString, strresGetString(psStringRes, STR_FE_BLUE));
            break;
          case 6:
            strcpy(tempString, strresGetString(psStringRes, STR_FE_PINK));
            break;
          case 7:
            strcpy(tempString, strresGetString(psStringRes, STR_FE_CYAN));
            break;
        }
        //				sprintf(tempString,"%d",player);
        return tempString;
      }

      return (char*)&NetPlay.players[i].name;
    }

  return NetPlay.players[0].name;
}

// to determine human/computer players and responsibilities of each..
bool isHumanPlayer(uint32_t player)
{
  bool val = (player2dpid[player] != 0);
  return val;
}

// returns player responsible for 'player'
uint32_t whosResponsible(uint32_t player)
{
  uint32_t c;
  int32_t i;

  c = ANYPLAYER;
  if (isHumanPlayer(player))
    c = player;

  else if (player == selectedPlayer)
    c = player;

  else
  {
    // crawl down array to find a responsible fellow,
    for (i = player; i >= 0; i--)
      if (isHumanPlayer(i))
        c = i;
    // else crawl up to find a responsible fellow
    if (c == ANYPLAYER)
      for (i = player; i < MAX_PLAYERS; i++)
        if (isHumanPlayer(i))
          c = i;
  }
  if (c == ANYPLAYER)
    DebugTrace("failed to find a player for {} \n", player);
  return c;
}

//returns true if selected player is responsible for 'player'
bool myResponsibility(uint32_t player)
{
  if (whosResponsible(player) == selectedPlayer)
    return true;
  return false;
}

//returns true if 'player' is responsible for 'playerinquestion'
bool responsibleFor(uint32_t player, uint32_t playerinquestion)
{
  if (whosResponsible(playerinquestion) == player)
    return true;
  return false;
}

// probably temporary. Places the camera on the players 1st droid or struct.
iVector cameraToHome(uint32_t player, bool scroll)
{
  iVector res;
  uint32_t x, y;
  STRUCTURE* psBuilding = nullptr;

  for (STRUCTURE* psS : apsStructLists[player])
    if (psS->pStructureType->type == REF_HQ) { psBuilding = psS; break; }

  if (psBuilding)
  {
    x = (psBuilding->x >> TILE_SHIFT);
    y = (psBuilding->y >> TILE_SHIFT);
  }
  else if (apsDroidLists[player])				// or first droid
  {
    x = (apsDroidLists[player].front()->x >> TILE_SHIFT);
    y = (apsDroidLists[player].front()->y >> TILE_SHIFT);
  }
  else if (apsStructLists[player])							// center on first struct
  {
    x = (apsStructLists[player].front()->x >> TILE_SHIFT);
    y = (apsStructLists[player].front()->y >> TILE_SHIFT);
  }
  else														//or map center.	
  {
    x = mapWidth / 2;
    y = mapHeight / 2;
  }

  if (scroll)
    requestRadarTrack(x << TILE_SHIFT, y << TILE_SHIFT);
  else
    setViewPos(x, y, true);

  res.x = x << TILE_SHIFT;
  res.y = map_TileHeight(x, y);
  res.z = y << TILE_SHIFT;
  return res;
}

// Required by the net library. It's the system message handler..
bool DirectPlaySystemMessageHandler(LPVOID mg)
{
  switch (static_cast<LPDPMSG_GENERIC>(mg)->dwType)
  {
    case DPSYS_DESTROYPLAYERORGROUP:	// player leaving the game
      if (static_cast<LPDPMSG_DESTROYPLAYERORGROUP>(mg)->dwPlayerType == DPPLAYERTYPE_PLAYER)
      {
        NETlogEntry("directplay leave player called...", 0, 0);
        MultiPlayerLeave(static_cast<LPDPMSG_DESTROYPLAYERORGROUP>(mg)->dpId);
      }
      break;

    case DPSYS_CREATEPLAYERORGROUP:	// player joining the game.
      MultiPlayerJoin(static_cast<LPDPMSG_CREATEPLAYERORGROUP>(mg)->dpId);
      break;

    case DPSYS_HOST:				// we have become host.
      NetPlay.bHost = true;
      break;

    default:
      break;
  }

  return (true);
}

// Recv Messages. Get a message and dispatch to relevant function.
bool recvMessage(void)
{
  NETMSG msg;
  DPID dp;
  uint32_t a;

  while (NETrecv(&msg) == true)			// for all incoming messages.
  {
    // messages only in game.
    if (!ingame.localJoiningInProgress)
      switch (msg.type)
      {
        case AUDIOMSG:
          recvAudioMsg(&msg);
          break;

        case NET_DROID:						// new droid of known type
          recvDroid(&msg);
          break;
        case NET_DROIDINFO:					//droid update info
          recvDroidInfo(&msg);
          break;
        case NET_DROIDDEST:					// droid destroy
          recvDestroyDroid(&msg);
          break;
        case NET_DESTROYXTRA:
          recvDestroyExtra(&msg);			// a generic destroy, complete wiht killer info.
          break;
        case NET_DROIDMOVE:					// move a droid to x,y command.
          recvDroidMove(&msg);
          break;
        case NET_GROUPORDER:				// an order for more than 1 droid.
          recvGroupOrder(&msg);
          break;
        case NET_CHECK_DROID:				// droid damage and position checks
          recvDroidCheck(&msg);
          break;
        case NET_CHECK_STRUCT:				// structure damage checks.
          recvStructureCheck(&msg);
          break;
        case NET_CHECK_POWER:				// Power level syncing.
          recvPowerCheck(&msg);
          break;
        case NET_TEXTMSG:					// simple text message
          recvTextMessage(&msg);
          break;
        case NET_BUILD:						// a build order has been sent.
          recvBuildStarted(&msg);
          break;
        case NET_BUILDFINISHED:				// a building is complete
          recvBuildFinished(&msg);
          break;
        case NET_STRUCTDEST:				// structure destroy
          recvDestroyStructure(&msg);
          break;

        //			case NET_WAYPOINT:					// add waypoint to droids.
        //				recvDroidWaypoint(&msg);
        //				break;
        case NET_SECONDARY:					// set a droids secondary order level.
          recvDroidSecondary(&msg);
          break;
        case NET_SECONDARY_ALL:					// set a droids secondary order level.
          recvDroidSecondaryAll(&msg);
          break;
        case NET_DROIDEMBARK:
          recvDroidEmbark(&msg);              //droid has embarked on a Transporter
          break;
        case NET_DROIDDISEMBARK:
          recvDroidDisEmbark(&msg);           //droid has disembarked from a Transporter
          break;
        case NET_REQUESTDROID:				// player requires a droid that they dont have.
          recvRequestDroid(&msg);
          break;
        //			case NET_REQUESTPLAYER:				// a new player requires information
        //				multiPlayerRequest(&msg);
        //				break;
        case NET_GIFT:						// an alliance gift from one player to another.
          recvGift(&msg);
          break;
        case NET_SCORESUBMIT:				//  a score update from another player
          recvScoreSubmission(&msg);
          break;
        //			case NET_DMATCHWIN:					// someone has won!.
        //				recvdMatchWinner(&msg);
        //				break;
        case NET_VTOL:
          recvHappyVtol(&msg);
          break;
        case NET_VTOLREARM:
          recvVtolRearm(&msg);
          break;
        case NET_LASSAT:
          recvLasSat(&msg);
          break;

        default:
          break;
      }
    /*
        // messages only during setup.
        if(ingame.localJoiningInProgress)
        {
          switch(msg.type)
          {
          case NET_PLAYERCOMPLETE:			// don't care about this!
            arenaPlayersReceived++;

            if (arenaPlayersReceived == MAX_PLAYERS)
            {
              ProcessDroidOrders();						// set droid orders....
              bMultiPlayer = TRUE;						// reinit mulitplay messaging

              useTheForce(FALSE);							// use the force.
              playerResponding();							// say hi.
              addDMatchDroid(1);							// each player adds a newdroid point.
            }
            else
            {
              // request the next player
              NetAdd(msg,0,NetPlay.dpidPlayer);				//our id
              NetAdd(msg,4,arenaPlayersReceived);				//player we require.
              msg.size = 8;
              msg.type = NET_REQUESTPLAYER;
              NETbcast(msg,TRUE);
            }
            break;

          case NET_FEATURES:								// feature set
            recvFeatures(&msg);							// **biggest message of them all!**
            break;

    //			case NET_STRUCT:								// structure set.
    //				receiveWholeStructure(&msg);
    //				break;

          default:
            break;
          }
        }
    */
    // messages usable all the time
    switch (msg.type)
    {
      case NET_TEMPLATE:					// new template
        recvTemplate(&msg);
        break;
      case NET_TEMPLATEDEST:				// template destroy
        recvDestroyTemplate(&msg);
        break;
      case NET_FEATUREDEST:				// feature destroy
        recvDestroyFeature(&msg);
        break;
      case NET_PING:						// diagnostic ping msg.
        recvPing(&msg);
        break;
      case NET_DEMOLISH:					// structure demolished.
        recvDemolishFinished(&msg);
        break;
      case NET_RESEARCH:					// some research has been done.
        recvResearch(&msg);
        break;
      case NET_LEAVING:					// player leaving nicely
        NetGet((&msg), 0, dp);
        MultiPlayerLeave(dp);
        break;
      case NET_WHOLEDROID:				// a complete droid description has arrived.
        receiveWholeDroid(&msg);
        break;
      case NET_OPTIONS:
        recvOptions(&msg);
        break;
      case NET_VERSION:
        recvVersionCheck(&msg);
        break;
      case NET_PLAYERRESPONDING:			// remote player is now playing
        NetGet((&msg), 0, a);
        ingame.JoiningInProgress[a] = false;	// player is with us!
        break;
      case NET_COLOURREQUEST:
        recvColourRequest(&msg);
        break;
      case NET_ARTIFACTS:
        recvMultiPlayerRandomArtifacts(&msg);
        break;
      case NET_ALLIANCE:
        recvAlliance(&msg, true);
        break;
      case NET_KICK: NetGet((&msg), 0, dp);
        if (NetPlay.dpidPlayer == dp)	// we've been told to leave.
          setPlayerHasLost(true);
        break;

      case NET_FIREUP:				// frontend only
        break;

      case NET_RESEARCHSTATUS:
        recvResearchStatus(&msg);
        break;

      default:
        //			NetGet((&msg),4,a);
        //			DBPRINTF(("wierdy message arrived, type:%d size:%d msg:%d ",msg.type,msg.size,a)); 
        //			return FALSE;
        break;
    }
  }

  return true;
}

// Research Stuff. Nat games only send the result of research procedures.

bool SendResearch(uint8_t player, uint32_t index)
{
  NETMSG m;
  uint8_t i;
  PLAYER_RESEARCH* pPlayerRes;

  NetAdd(m, 0, player);						// player researching
  NetAdd(m, 1, index);								// reference into topic.

  m.size = 5;
  m.type = NET_RESEARCH;

  // teamplay games share research....

  if (game.type == TEAMPLAY || game.type == SKIRMISH)
  {
    pPlayerRes = asPlayerResList[player];
    pPlayerRes += index;
    for (i = 0; i < MAX_PLAYERS; i++)
      if (alliances[i][player] == ALLIANCE_FORMED)
      {
        pPlayerRes = asPlayerResList[i];
        pPlayerRes += index;
        if (IsResearchCompleted(pPlayerRes) == false)
        {
          MakeResearchCompleted(pPlayerRes);		// do the research for that player
          researchResult(index, i, false);
        }
      }
  }

  return (NETbcast(&m, false));
}

// recv a research topic that is now complete.
bool recvResearch(NETMSG* m)
{
  uint8_t player, i;
  uint32_t index;
  PLAYER_RESEARCH* pPlayerRes;
  RESEARCH* pResearch;

  player = m->body[0];
  NetGet(m, 1, index);								// get the index

  pPlayerRes = asPlayerResList[player];
  pPlayerRes += index;
  if (IsResearchCompleted(pPlayerRes) == false)
  {
    MakeResearchCompleted(pPlayerRes);
    researchResult(index, player, false);

    //take off the power if available.
    pResearch = asResearch + index;
    usePower(player, pResearch->researchPower);
  }

  // teamplay games share research....
  if (game.type == TEAMPLAY || game.type == SKIRMISH)
    for (i = 0; i < MAX_PLAYERS; i++)
      if (alliances[i][player] == ALLIANCE_FORMED)
      {
        pPlayerRes = asPlayerResList[i];
        pPlayerRes += index;
        if (IsResearchCompleted(pPlayerRes) == false)
        {
          MakeResearchCompleted(pPlayerRes);		// do the research for that player
          researchResult(index, i, false);
        }
      }

  return true;
}

// New research stuff, so you can see what others are up to!

// inform others, I'm researching this.

bool sendReseachStatus(STRUCTURE* psBuilding, uint32_t index, uint8_t player, bool bStart)
{
  NETMSG m;
  uint32_t nil = 0;
  if (!myResponsibility(player) || gameTime < 5)
    return true;

  NetAdd(m, 0, player);				// player researching
  uint8_t start = static_cast<uint8_t>(bStart);
  NetAdd(m, 1, start);	// start stop..	
  if (psBuilding)
    NetAdd(m, 2, psBuilding->id);	// res lab.
  else
    NetAdd(m, 2, nil);			// res lab.
  NetAdd(m, 6, index);				// topic.

  m.size = 10;
  m.type = NET_RESEARCHSTATUS;

  return (NETbcast(&m, false));
}

bool recvResearchStatus(NETMSG* pMsg)
{
  STRUCTURE* psBuilding;
  PLAYER_RESEARCH* pPlayerRes;
  RESEARCH_FACILITY* psResFacilty;
  RESEARCH* pResearch;
  uint8_t player, bStart;
  uint32_t index, buildingId;

  NetGet(pMsg, 0, player);				// player researching
  NetGet(pMsg, 1, bStart);				// start stop..	
  NetGet(pMsg, 2, buildingId);			// res lab.
  NetGet(pMsg, 6, index);				// topic.

  pPlayerRes = asPlayerResList[player] + index;

  // psBuilding may be null if finishing.
  if (bStart)							//starting research
  {
    psBuilding = IdToStruct(buildingId, player);
    if (psBuilding)					// set that facility to research
    {
      psResFacilty = (RESEARCH_FACILITY*)psBuilding->pFunctionality;
      if (psResFacilty->psSubject != nullptr)
        cancelResearch(psBuilding);
      pResearch = (asResearch + index);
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
    }
  }
  else								// finished/cancelled research
  {
    if (buildingId == 0)				// find the centre doing this research.(set building
    {
      // go through the structs to find the centre that's doing this topic)
      psBuilding = nullptr;
      for (STRUCTURE* psS : apsStructLists[player])
        if (psS->pStructureType->type == REF_RESEARCH && psS->status == SS_BUILT && ((RESEARCH_FACILITY*)psS->pFunctionality)->
          psSubject && ((RESEARCH_FACILITY*)psS->pFunctionality)->psSubject->ref - REF_RESEARCH_START == index)
        { psBuilding = psS; break; }
    }
    else
      psBuilding = IdToStruct(buildingId, player);

    if (IsResearchCompleted(pPlayerRes))
      return true;

    // stop that facility doing any research.
    if (psBuilding)
      cancelResearch(psBuilding);
  }
  return true;
}

// Text Messaging between players. proceed string with players to send to.
// eg "123 hi there" sends "hi there" to players 1,2 and 3.
bool sendTextMessage(const char* pStr, bool all)
{
  NETMSG m;
  bool normal = true;
  bool sendto[MAX_PLAYERS];
  uint32_t i;
  CHAR display[MAX_CONSOLE_STRING_LENGTH];
  bool bEncrypting;

  if (!ingame.localOptionsReceived)
    return true;

  bEncrypting = NetPlay.bEncryptAllPackets;
  NetPlay.bEncryptAllPackets = false;

  for (i = 0; i < MAX_PLAYERS; i++)
    sendto[i] = 0;

  for (i = 0; ((pStr[i] >= '0') && (pStr[i] <= '8')); i++)		// for each numeric char encountered..
  {
    sendto[pStr[i] - '0'] = true;
    normal = false;
  }

  NetAdd(m, 0, NetPlay.dpidPlayer);
  memcpy(&(m.body[4]), &(pStr[i]), strlen(&(pStr[i])) + 1);		// copy message in.
  m.size = static_cast<uint16_t>(strlen(&(pStr[i])) + 5);						// package the message up and send it.
  m.type = NET_TEXTMSG;

  if (all)
    NETbcast(&m, false);
  else if (normal)
    for (i = 0; i < MAX_PLAYERS; i++)
      if (openchannels[i] && isHumanPlayer(i))
        NETsend(&m, player2dpid[i], false);
      else
        for (i = 0; i < MAX_PLAYERS; i++)
          if (sendto[i] && isHumanPlayer(i))
            NETsend(&m, player2dpid[i], false);

  NetPlay.bEncryptAllPackets = bEncrypting;

  for (i = 0; NetPlay.players[i].dpid != NetPlay.dpidPlayer; i++);	//findplayer
  strcpy(display, NetPlay.players[i].name);						// name
  strcat(display, " : ");											// seperator
  strcat(display, pStr);											// add message
  addConsoleMessage(display, DEFAULT_JUSTIFY);						// display

  return true;
}

// Write a message to the console.
bool recvTextMessage(NETMSG* pMsg)
{
  DPID dpid;
  uint32_t i;
  char msg[MAX_CONSOLE_STRING_LENGTH];

  NetGet(pMsg, 0, dpid);
  for (i = 0; NetPlay.players[i].dpid != dpid; i++);		//findplayer

  strcpy(msg, NetPlay.players[i].name);					// name
  strcat(msg, " : ");								// seperator
  strcat(msg, &(pMsg->body[4]));					// add message
  addConsoleMessage((char*)&msg, DEFAULT_JUSTIFY);// display it.

  // make some noise!
  if (titleMode == MULTIOPTION || titleMode == MULTILIMIT)
    audio_PlayTrack(FE_AUDIO_MESSAGEEND);
  else if (!ingame.localJoiningInProgress)
    audio_PlayTrack(ID_SOUND_MESSAGEEND);

  return true;
}

// Templates

// send a newly created template to other players
bool sendTemplate(DROID_TEMPLATE* pTempl)
{
  NETMSG m;

  if (pTempl == nullptr)
  {
#ifdef _DEBUG
    Fatal("sendTemplate: TELL ALEXL NOW!!!THIS IS THE BUG THAT ISNT FIXED!!!");
#endif
    return true;
  }

  m.body[0] = static_cast<uint8_t>(selectedPlayer);						//player to attach template to
  memcpy(&(m.body[1]), pTempl, sizeof(DROID_TEMPLATE));			//the template itself
  m.size = static_cast<uint16_t>(sizeof(DROID_TEMPLATE) + 1);
  m.type = NET_TEMPLATE;
  return (NETbcast(&m, false));
}

// receive a template created by another player
bool recvTemplate(NETMSG* m)
{
  uint8_t player;
  DROID_TEMPLATE* psTempl;
  DROID_TEMPLATE t;

  player = static_cast<uint8_t>(m->body[0]);

  ASSERT_TEXT(player < MAX_PLAYERS, "recvtemplate: invalid player size:%d");

  if (m->size < sizeof(DROID_TEMPLATE))
  {
#ifdef _DEBUG
    Fatal("recvTemplate: invalid template recvd. THIS IS THE BUG THAT ISNT FIXED!!!");
#endif
    return true;
  }

  memcpy(&t, &(m->body[1]), sizeof(DROID_TEMPLATE));

  psTempl = IdToTemplate(t.multiPlayerID, player);
  if (psTempl)												// already exists.	
  {
    t.psNext = psTempl->psNext;
    memcpy(psTempl, &t, sizeof(DROID_TEMPLATE));
  }
  else
  {
    addTemplate(player, &t);
    apsDroidTemplates[player]->ref = REF_TEMPLATE_START;	// templates are the odd one out!
  }
  return true;
}

// inform others that you no longer have a template

bool SendDestroyTemplate(DROID_TEMPLATE* t)
{
  NETMSG m;

  m.body[0] = static_cast<char>(selectedPlayer);			// send player number	

  // send id of template to destroy
  NetAdd(m, 1, (t->multiPlayerID));
  m.size = 5;

  m.type = NET_TEMPLATEDEST;

  return (NETbcast(&m, false));
}

// acknowledge another player no longer has a template
bool recvDestroyTemplate(NETMSG* m)
{
  uint32_t player, targetref;
  DROID_TEMPLATE* psTempl,* psTempPrev;

  player = m->body[0];								// decode the message
  NetGet(m, 1, targetref);

  psTempPrev = nullptr;									// first find it.
  for (psTempl = apsDroidTemplates[player]; psTempl; psTempl = psTempl->psNext)
  {
    if (psTempl->multiPlayerID == targetref)
      break;
    psTempPrev = psTempl;
  }

  if (psTempl)										// if we found itthen delete it.
  {
    if (psTempPrev)									// Update list pointers.
      psTempPrev->psNext = psTempl->psNext;		// It's down the list somewhere ?
    else
      apsDroidTemplates[player] = psTempl->psNext;// It's at the root ?	
    delete psTempl;									// Delete the template.
  }
  return (true);
}

// Features 

// send a destruct feature message.
bool SendDestroyFeature(FEATURE* pF)
{
  NETMSG m;

  // only send the destruction if the feature is our responsibility
  NetAdd(m, 0, pF->id);
  m.size = sizeof(pF->id);
  m.type = NET_FEATUREDEST;

  return (NETbcast(&m, true));
}

// process a destroy feature msg.
bool recvDestroyFeature(NETMSG* pMsg)
{
  FEATURE* pF;
  uint32_t id;

  NetGet(pMsg, 0, id);														// get feature id

  //	for(pF = apsFeatureLists[0]; pF && (pF->id  != id);	pF = pF->psNext);	// find the feature
  pF = IdToFeature(id, ANYPLAYER);

  if ((pF == nullptr))													// if already a gonner.
    return false;														// feature wasnt found anyway.

  bMultiPlayer = false;													// remove, don't broadcast.
  removeFeature(pF);
  bMultiPlayer = true;

  return true;
}

// a generic destroy function, with killer info included.
bool sendDestroyExtra(BASE_OBJECT* psKilled, BASE_OBJECT* psKiller)
{
  NETMSG m;
  uint32_t n = 0;

  UNUSEDPARAMETER(psKilled);
  /*	if(psKilled != NULL)
    {
      NetAdd(m,4,psKilled->id);	// id of thing killed
    }
    else
    {
      NetAdd(m,4,n);
    }
  */
  if (psKiller != nullptr)
    NetAdd(m, 0, psKiller->id);	// id of killer.
  else
    NetAdd(m, 0, n);

  m.type = NET_DESTROYXTRA;
  m.size = 4;

  return NETbcast(&m, false);
}

bool recvDestroyExtra(NETMSG* pMsg)
{
  //	BASE_OBJECT	*psKilled;
  //	UDWORD		 killedId;

  BASE_OBJECT* psSrc;
  uint32_t srcId;

  DROID* psKiller;
  /*
    NetGet(pMsg,0,killedId);					// remove as normal
    if(killedId !=0)
    {
      psKilled = IdToPointer(killedId,ANYPLAYER);
      if(psKilled)
      {
        switch(psKilled->type)
        {
        case OBJ_DROID:
          recvDestroyDroid(pMsg);
          break;
        case OBJ_STRUCTURE:
          recvDestroyStructure(pMsg);
          break;
        case OBJ_FEATURE:
          recvDestroyFeature(pMsg);
          break;
        }
      }
    }
  */
  NetGet(pMsg, 0, srcId);
  if (srcId != 0)
  {
    psSrc = IdToPointer(srcId, ANYPLAYER);

    if (psSrc && (psSrc->type == OBJ_DROID))		// process extra bits.
    {
      psKiller = (DROID*)psSrc;
      if (psKiller)
        psKiller->numKills++;
      cmdDroidUpdateKills(psKiller);
      return true;
    }
  }
  return false;
}

// Network Audio packet processor.
bool recvAudioMsg(NETMSG* pMsg)
{
  NETplayIncomingAudio(pMsg);
  return true;
}

// Network File packet processor.
bool recvMapFileRequested(NETMSG* pMsg)
{
  // another player is requesting the map
  if (!NetPlay.bHost)
    return true;

  return true;
}
