#include "pch.h"
#include "Display.h"								// for checking if droid in view.
#include "frontend.h"								// for titlemode
#include "geometry.h"								// for gettilestructure
#include "gtime.h"
#include "hci.h"									// for byte packing funcs.
#include "Map.h"
#include "mapgrid.h"								// for move droids directly.
#include "multiplay.h"
#include "multistat.h"
#include "NetPlayStub.h"
#include "Objects.h"
#include "order.h"
#include "power.h"									// for power checks
#include "Stats.h"
// ////////////////////////////////////////////////////////////////////////////
// function definitions
bool sendCheck(void);							// send/recv  check info
bool recvDroidCheck(NETMSG* pMsg);
bool recvStructureCheck(NETMSG* pMsg);
bool recvPowerCheck(NETMSG* pMsg);
bool recvPing(NETMSG* pMsg);
bool sendScoreCheck(void);							//score

static bool sendStructureCheck(void);							//Structure 
bool sendPowerCheck(bool now);						//power
static void packageCheck(uint32_t i, NETMSG* pMsg, DROID* pD);

static bool sendDroidCheck(void);							//droids
uint32_t averagePing(void);
bool sendPing(void);							// send/recv Ping information

static void highLevelDroidUpdate(DROID* psDroid, uint32_t x, uint32_t y, uint32_t state, uint32_t order,
                                 //UDWORD orderX,
                                 //UDWORD orderY, 
                                 BASE_OBJECT* psTarget, uint32_t numKills);

static void onscreenUpdate(DROID* pDroid, uint32_t dam,		// the droid and its damage
                           uint32_t x, uint32_t y,			// the ideal position
                           FRACT fx, FRACT fy,				// the ideal fractional position
                           uint16_t dir,					// direction it should facing
                           DROID_ORDER order);			// what it should be doing

static void offscreenUpdate(DROID* pDroid, uint32_t dam, uint32_t x, uint32_t y, FRACT fx, FRACT fy, uint16_t dir, DROID_ORDER order);

// ////////////////////////////////////////////////////////////////////////////
// Defined numeric values
#define AV_PING_FREQUENCY	45000					// how often to update average pingtimes. in approx millisecs.
#define PING_FREQUENCY		12000					// how often to update pingtimes. in approx millisecs.
#define STRUCT_FREQUENCY	700						// how often (ms) to send a structure check.
#define DROID_FREQUENCY		1000					// how ofter (ms) to send droid checks
#define POWER_FREQUENCY		10000					// how often to send power levels
#define SCORE_FREQUENCY		25000					// how often to update global score.

#define SYNC_PANIC			40000					// maximum time before doing a dirty fix.

static uint32_t PingSend[MAX_PLAYERS];	//stores the time the ping was called.

// ////////////////////////////////////////////////////////////////////////////
// test traffic level.
static bool okToSend()
{
  //update checks	& go no further if any exceeded.
  if ((NETgetRecentBytesSent() + NETgetRecentBytesRecvd()) >= game.bytesPerSec)
    return false;

  if (NETgetRecentPacketsSent() >= game.packetsPerSec)
    return false;

  return true;
}

// ////////////////////////////////////////////////////////////////////////////
// Droid checking info. keep position and damage in sync.
bool sendCheck(void)
{
  static uint32_t chooser = 0;
  uint32_t i;

  NETgetBytesSent();			// update stats.
  NETgetBytesRecvd();
  NETgetPacketsSent();
  NETgetPacketsRecvd();

  // dont send checks till all players are present.
  for (i = 0; i < MAX_PLAYERS; i++)
    if (isHumanPlayer(i) && ingame.JoiningInProgress[i])
      return true;
  // send Checks. note each send has it's own send criteria, so might not send anything.
  if (okToSend())
    sendPing();
  if (okToSend())
    sendStructureCheck();
  if (okToSend())
    sendPowerCheck(false);
  if (okToSend())
    sendScoreCheck();
  if (okToSend())
    sendDroidCheck();
  return true;
}

// ////////////////////////////////////////////////////////////////////////////
// pick a droid to send, NULL otherwise.
static DROID* pickADroid(void)
{
  DROID* pD = nullptr;						// current droid we're checking
  uint32_t i;
  static uint32_t droidnum = 0;						// how far down the playerlist to go.
  static uint32_t player = 0;						// current player we're checking
  static uint32_t maxtrys = 0;

  if (!myResponsibility(player))				// dont send stuff that's not our problem.
  {
    player ++;									// next player next time.
    player = player % MAX_PLAYERS;
    droidnum = 0;

    if (maxtrys < MAX_PLAYERS)
    {
      maxtrys++;
      return pickADroid();
    }
    maxtrys = 0;
    return nullptr;
  }

  pD = nullptr;										// get the droid to send to everyone
  i = 0;
  for (DROID* psIter : apsDroidLists[player])		// CRITERIA FOR PICKADROID
  {
    if (i == droidnum) { pD = psIter; break; }
    i++;
  }

  if (pD == nullptr)								// droid is no longer there or list end.
  {
    player ++;										// next player next time.
    player = player % MAX_PLAYERS;
    droidnum = 0;

    if (maxtrys < MAX_PLAYERS)
    {
      maxtrys++;
      return pickADroid();
    }
    maxtrys = 0;
    return nullptr;
  }

  droidnum++;
  maxtrys = 0;

  return pD;
}

// ///////////////////////////////////////////////////////////////////////////
// send a droid info packet.
static bool sendDroidCheck(void)
{
  DROID* pD;
  NETMSG msg;
  uint32_t i = 0, count = 0;
  static uint32_t lastSent = 0;					// last time a struct was sent.
  uint32_t toSend = 4;
  if (lastSent > gameTime)
    lastSent = 0;
  if ((gameTime - lastSent) < DROID_FREQUENCY)	// only send a struct send if not done recently.
    return true;

  lastSent = gameTime;
  msg.size = 0;

  switch (game.bytesPerSec)
  {
    case IPXBYTESPERSEC:
      toSend = 6;
      break;

    case INETBYTESPERSEC:
    case CABLEBYTESPERSEC:
    case DEFAULTBYTESPERSEC:
    case MODEMBYTESPERSEC: default:
      toSend = 4;
      break;
  }

  while (count < toSend)	// send x droids.
  {
    pD = pickADroid();

    if (pD)
      packageCheck(i, &msg, pD);

    i = msg.size;
    count = count + 1;
  }

  msg.type = NET_CHECK_DROID;
  NETbcast(&msg,false);

  return true;
}

// ////////////////////////////////////////////////////////////////////////////
// Send a Single Droid Check message
static void packageCheck(uint32_t i, NETMSG* pMsg, DROID* pD)
{
  //	UDWORD packtemp;
  pMsg->body[i + 0] = static_cast<CHAR>(pD->player);
  pMsg->body[i + 1] = static_cast<CHAR>(pD->order);		// order being executed
  NetAdd2(pMsg, i+2, pD->id);				// droid id
  NetAdd2(pMsg, i+6, pD->secondaryOrder);
  NetAdd2(pMsg, i+10, pD->body);				// damage points
  NetAdd2(pMsg, i+14, pD->direction);			// direction

  if (pD->order == DORDER_ATTACK || pD->order == DORDER_MOVE || pD->order == DORDER_RTB || pD->order == DORDER_RTR)
  {
    NetAdd2(pMsg, i+16, pD->sMove.fx);			//fraction move pos
    NetAdd2(pMsg, i+20, pD->sMove.fy);
  }
  else
  {
    NetAdd2(pMsg, i+16, pD->x);					//non fractional move pos
    NetAdd2(pMsg, i+20, pD->y);
  }

  if (pD->order == DORDER_ATTACK)
    NetAdd2(pMsg, i+24, pD->psTarget->id);		// target id
  else if (pD->order == DORDER_MOVE)
  {
    NetAdd2(pMsg, i+24, pD->orderX);
    NetAdd2(pMsg, i+26, pD->orderY);
  }
  NetAdd2(pMsg, i+28, ((uint16_t)pD->numKills));		// droid kills

  pMsg->size = static_cast<uint16_t>(pMsg->size + 30);
}

// ////////////////////////////////////////////////////////////////////////////
// receive a check and update the local world state accordingly
bool recvDroidCheck(NETMSG* m)
{
  FRACT fx, fy;
  uint32_t ref, player, x, y, bod, target = 0;//,dir;
  uint16_t dir, numkills;
  DROID_ORDER ord;
  bool onscreen;
  DROID* pD;
  BASE_OBJECT* psTarget = nullptr;
  uint32_t i, state, tx = 0, ty = 0;

  i = 0;
  while (i < m->size)
  {
    // obtain information about remote droid.
    player = m->body[i + 0];
    ord = static_cast<DROID_ORDER>(m->body[i + 1]);								// droid id.
    NetGet(m, i+2, ref);
    NetGet(m, i+6, state);
    NetGet(m, i+10, bod);							// Damage update.
    NetGet(m, i+14, dir);

    if (ord == DORDER_ATTACK || ord == DORDER_MOVE || ord == DORDER_RTB || ord == DORDER_RTR)	// detailed position info mode
    {
      NetGet(m, i+16, fx);
      NetGet(m, i+20, fy);
    }
    else
    {
      NetGet(m, i+16, x);				// dont pack since could be sending fractional vals anyway.
      NetGet(m, i+20, y);
    }

    if (ord == DORDER_ATTACK)
      NetGet(m, i+24, target);
    else if (ord == DORDER_MOVE)
    {
      NetGet(m, i+24, tx);
      NetGet(m, i+26, ty);
    }
    NetGet(m, i+28, numkills);

    i = i + 30;

    //////////////////////////////////////

    if (!(IdToDroid(ref, player, &pD)))				// find the droid in question
    {
      NETlogEntry("Recvd Unknown droid info. val=player", 0, player);
      DebugTrace("Received Checking Info for an unknown (As yet) droid player:{} ref:{}\n", player, ref);
      return true;								//Recvd checking info for an unknown droid
    }

    if (target)
      psTarget = IdToPointer(target,ANYPLAYER);	// get the target in question.

    //////////////////////////////////////
    // decide how to sync it.
    if (DrawnInLastFrame(pD->sDisplay.frameNumber) && (pD->sDisplay.screenX < DISP_WIDTH()) && (pD->sDisplay.screenY <
      DISP_HEIGHT))  // check for onscreen
    {
      if (pD->visible[selectedPlayer])
        onscreen = true;						// onscreen and visible
      else
        onscreen = false;						// onscreen, but not visible.
    }
    else
      onscreen = false;							// not onscreen.

    if (ingame.PingTimes[player] > PING_LIMIT)		// if it's a big ping then don't do a smooth move.
      onscreen = false;

    //		if( pD->lastSync > gameTime)pD->lastSync =0;
    //		if(  (gameTime - pD->lastSync) > SYNC_PANIC )	// if it's been a while then jump it.
    //		{
    //			onscreen = FALSE;
    //		}

    //////////////////////////////////////
    /// now do the update.

    if (vtolDroid(pD))
      onscreenUpdate(pD, bod, x, y, fx, fy, dir, ord);
    else if (onscreen)
      onscreenUpdate(pD, bod, x, y, fx, fy, dir, ord);
    else
      offscreenUpdate(pD, bod, x, y, fx, fy, dir, ord);

    //////////////////////////////////////
    // now make note of how accurate the world model is for this droid.	// if droid is close then remember.
    if (fabs(x - pD->x) < (TILE_UNITS * 2) || fabs(y - pD->y) < (TILE_UNITS * 2))
      pD->lastSync = gameTime;								// note we did a reasonable job.

    //////////////////////////////////////
    // now update the higher level stuff
    if (!vtolDroid(pD))
      highLevelDroidUpdate(pD, x, y, state, ord, psTarget, numkills);

    // done this droid, move on to next.
  }

  return true;
}

// ////////////////////////////////////////////////////////////////////////////

// ////////////////////////////////////////////////////////////////////////////
// higher order droid updating. Works mainly at the order level. comes after the main sync.
static void highLevelDroidUpdate(DROID* psDroid, uint32_t x, uint32_t y,
                                 //UDWORD state, UDWORD order,UDWORD orderX,UDWORD orderY,
                                 uint32_t state, uint32_t order, BASE_OBJECT* psTarget, uint32_t numKills)
{
  // update kill rating.
  psDroid->numKills = static_cast<uint16_t>(numKills);

  // remote droid is attacking, not here tho!
  if (order == DORDER_ATTACK && psDroid->order != DORDER_ATTACK && psTarget)
  {
    turnOffMultiMsg(true);
    orderDroidObj(psDroid, DORDER_ATTACK, psTarget);
    turnOffMultiMsg(false);
  }
  // secondary orders.
  if (psDroid->secondaryOrder != state)
    psDroid->secondaryOrder = state;

  // see how well the sync worked, optionally update.
  // offscreen updates will make this ok each time.
  if (psDroid->order == DORDER_NONE && order == DORDER_NONE)
    if ((fabs(x - psDroid->x) > (TILE_UNITS * 2))		// if more than 2 tiles wrong.
      || (fabs(y - psDroid->y) > (TILE_UNITS * 2)))
    {
      turnOffMultiMsg(true);
      orderDroidLoc(psDroid, DORDER_MOVE, x, y);
      turnOffMultiMsg(false);
    }
}

// ////////////////////////////////////////////////////////////////////////////
// droid on screen needs modifying
static void onscreenUpdate(DROID* psDroid, uint32_t dam, uint32_t x, uint32_t y, FRACT fx, FRACT fy, uint16_t dir, DROID_ORDER order)
{
  BASE_OBJECT* psClickedOn;
  bool bMouseOver = false;

  UNUSEDPARAMETER(order);
  UNUSEDPARAMETER(x);
  UNUSEDPARAMETER(y);
  UNUSEDPARAMETER(fy);
  UNUSEDPARAMETER(fx);
  UNUSEDPARAMETER(dir);

  psClickedOn = mouseTarget();
  if (psClickedOn != nullptr && psClickedOn->type == OBJ_DROID)
    if (psClickedOn->id == psDroid->id && mouseDown(MOUSE_RMB))
      bMouseOver = true;						// override, so you dont see the updates.

  if (!bMouseOver)
    psDroid->body = dam;						// update damage

  //	if(psDroid->order == DORDER_NONE || (psDroid->order == DORDER_GUARD && psDroid->action == DACTION_NONE) )
  //	{
  //		psDroid->direction	 = dir  %360;				//update rotation
  //	}
}

// ////////////////////////////////////////////////////////////////////////////
// droid offscreen needs modyfying.
static void offscreenUpdate(DROID* psDroid, uint32_t dam, uint32_t x, uint32_t y, FRACT fx, FRACT fy, uint16_t dir, DROID_ORDER order)
{
  uint32_t oldx, oldy;
  PROPULSION_STATS* psPropStats;
  int32_t xdiff, ydiff, distSq;

  // stage one, update the droids position & info, LOW LEVEL STUFF.
  if (order == DORDER_ATTACK || order == DORDER_MOVE || order == DORDER_RTB || order == DORDER_RTR)	// move order
  {
    // calculate difference between remote and local
    xdiff = psDroid->x - static_cast<uint16_t>(fx);
    ydiff = psDroid->y - static_cast<uint16_t>(fy);
    distSq = (xdiff * xdiff) + (ydiff * ydiff);

    // if more than  2 squares, jump it.
    if (distSq > (2 * TILE_UNITS) * (2 * TILE_UNITS))
      if ((static_cast<uint32_t>(fx) != 0) && (static_cast<uint32_t>(fy) != 0))
      {
        oldx = psDroid->x;
        oldy = psDroid->y;

        psDroid->sMove.fx = fx;							//update x
        psDroid->sMove.fy = fy;							//update y

        psDroid->x = static_cast<uint16_t>(fx);					//update move progress
        psDroid->y = static_cast<uint16_t>(fy);
        gridMoveObject((BASE_OBJECT*)psDroid, static_cast<int32_t>(oldx), static_cast<int32_t>(oldy));

        psDroid->direction = static_cast<uint16_t>(dir % 360);		// update rotation

        // reroute the droid.
        turnOffMultiMsg(true);
        moveDroidTo(psDroid, psDroid->sMove.DestinationX, psDroid->sMove.DestinationY);
        turnOffMultiMsg(false);
      }
  }
  else
  {
    oldx = psDroid->x;
    oldy = psDroid->y;
    psDroid->x = static_cast<uint16_t>(x);						//update x
    psDroid->y = static_cast<uint16_t>(y);						//update y
    gridMoveObject((BASE_OBJECT*)psDroid, static_cast<int32_t>(oldx), static_cast<int32_t>(oldy));
    psDroid->direction = static_cast<uint16_t>(dir % 360);				// update rotation
  }

  psDroid->body = dam;								// update damage

  // stop droid if remote droid has stopped.
  if ((order == DORDER_NONE || order == DORDER_GUARD) && !(psDroid->order == DORDER_NONE || psDroid->order == DORDER_GUARD))
  {
    turnOffMultiMsg(true);
    moveStopDroid(psDroid);
    turnOffMultiMsg(false);
  }

  // snap droid(if on ground)  to terrain level at x,y.
  psPropStats = &asPropulsionStats[psDroid->asBits[COMP_PROPULSION].nStat];
    if (psPropStats->propulsionType != LIFT)		// if not airborne.
    psDroid->z = map_Height(psDroid->x, psDroid->y);
}

// ////////////////////////////////////////////////////////////////////////
// ////////////////////////////////////////////////////////////////////////
// Structure Checking, to ensure smoke and stuff is consistent across machines.
// this func is recursive!
static STRUCTURE* pickAStructure(void)
{
  static uint32_t player = 0;					// player currently checking.
  static uint32_t snum = 0;						// structure index for this player.
  STRUCTURE* pS = nullptr;
  static uint32_t maxtrys = 0;				// don't loop forever if failing/.
  uint32_t i;

  if (!myResponsibility(player))			// dont send stuff that's not our problem.
  {
    player ++;								// next player next time.
    player = player % MAX_PLAYERS;
    snum = 0;

    if (maxtrys < MAX_PLAYERS)
    {
      maxtrys ++;
      return pickAStructure();
    }
    maxtrys = 0;
    return nullptr;
  }

  pS = nullptr;								// find the strucutre
  i = 0;
  for (STRUCTURE* psIter : apsStructLists[player])
  {
    if (i == snum) { pS = psIter; break; }
    i++;
  }

  if (pS == nullptr)								// last structure or no structures at all
  {
    player ++;								// go onto the next player
    player = player % MAX_PLAYERS;
    snum = 0;

    if (maxtrys < MAX_PLAYERS)
    {
      maxtrys ++;
      return pickAStructure();
    }
    maxtrys = 0;
    return nullptr;
  }
  snum ++;										// next structure next time

  maxtrys = 0;
  return pS;
}

// ////////////////////////////////////////////////////////////////////////
// Send structure information.
static bool sendStructureCheck(void)
{
  static uint32_t lastSent = 0;					// last time a struct was sent.
  NETMSG m;
  STRUCTURE* pS;

  if (lastSent > gameTime)
    lastSent = 0;
  if ((gameTime - lastSent) < STRUCT_FREQUENCY)	// only send a struct send if not done recently.
    return true;
  lastSent = gameTime;

  pS = pickAStructure();
  if (pS && (pS->status == SS_BUILT))			// only send info about complete buildings.
  {
    m.body[0] = static_cast<char>(pS->player);			// send struct details
    NetAdd(m, 1, pS->id);

    NetAdd(m, 5, pS->body);					// damage 
    NetAdd(m, 7, pS->pStructureType->ref);	// building type.
    NetAdd(m, 11, pS->x);						//position
    NetAdd(m, 13, pS->y);
    NetAdd(m, 15, pS->z);
    NetAdd(m, 17, pS->direction);

    m.type = NET_CHECK_STRUCT;
    m.size = 19;

    // functionality.
    if (pS->pStructureType->type == REF_RESEARCH)
    {
      NetAdd(m, 19, ((uint8_t)((RESEARCH_FACILITY*)pS->pFunctionality)->capacity ));
      m.size += 1;
    }
    if (pS->pStructureType->type == REF_FACTORY ||
      //			pS->pStructureType->type == REF_CYBORG_FACTORY ||
      pS->pStructureType->type == REF_VTOL_FACTORY)
    {
      NetAdd(m, 19, ((uint8_t)((FACTORY*)pS->pFunctionality)->capacity ));
      m.size += 1;
    }
    if (pS->pStructureType->type == REF_POWER_GEN)
    {
      NetAdd(m, 19, ((uint8_t)((POWER_GEN*)pS->pFunctionality)->capacity));
      m.size += 1;
    }

    NETbcast(&m,false);
  }
  return true;
}

// receive checking info about a structure and update local world state
bool recvStructureCheck(NETMSG* m)
{
  uint16_t x, y, z, dir;
  uint32_t ref, type, j;
  uint8_t i, player;
  uint8_t cap;
  STRUCTURE* pS;
  STRUCTURE_STATS* psStats;

  player = m->body[0];
  NetGet(m, 1, ref);

  pS = IdToStruct(ref, player);
  if (pS)
  {
    NetGet(m, 5, pS->body);							// Damage update.
    NetGet(m, 17, pS->direction);
  }
  else												// structure wasn't found, create it.
  {
    NetGet(m, 7, type);
    NetGet(m, 11, x);
    NetGet(m, 13, y);
    NetGet(m, 15, z);
    NetGet(m, 17, dir);

    NETlogEntry("scheck:structure check failed, adding struct. val=type", 0, type - REF_STRUCTURE_START);

    for (i = 0; (i < numStructureStats) && (asStructureStats[i].ref != type); i++);
    psStats = &(asStructureStats[i]);

    // check for similar buildings, to avoid overlaps
    if (TILE_HAS_STRUCTURE(mapTile(x>>TILE_SHIFT,y>>TILE_SHIFT)))
    {
      NETlogEntry("scheck:Tile has structure val=player", 0, player);

      // if correct type && player then complete & modify
      pS = getTileStructure(x >> TILE_SHIFT, y >> TILE_SHIFT);

      if (pS && (pS->pStructureType->type == type) && (pS->player == player))
      {
        pS->direction = dir;
        pS->id = ref;
        if (pS->status != SS_BUILT)
        {
          pS->status = SS_BUILT;
          buildingComplete(pS);
        }
        NETlogEntry("scheck: fixed?", 0, player);
      }
      // wall becoming a cornerwall
      else if (pS->pStructureType->type == REF_WALL)
      {
        if (psStats->type == REF_WALLCORNER)
        {
          NETlogEntry("scheck: fixed wall->cornerwall", 0, 0);
          removeStruct(pS, true);

          powerCalc(false);	// turn off power
          pS = buildStructure(psStats, x, y, player,true);
          powerCalc(true);	//turn on power

          if (pS)
            pS->id = ref;
          else
          {
            NETlogEntry("scheck: failed to upgrade wall!", 0, player);
            return false;
          }
        }
      }
      else
      {
        NETlogEntry("scheck:Tile did not have correct type or player val=player", 0, player);
        return false;
      }
      // else remove local copy. with a bang (make it look like an explosion, itll update next time around).
      // ?? dunno if we should do this!
      //		return TRUE;					// structure exists already there....
    }
    else
    {
      NETlogEntry("scheck: didn't find structure at all, building it", 0, 0);

      //			buildFlatten(psStats, x,y,z);
      //			levelGround(x,y,z,
      //				((STRUCTURE_STATS *)psStats)->baseWidth,
      //				((STRUCTURE_STATS *)psStats)->baseBreadth);

      powerCalc(false);	// turn off power
      pS = buildStructure(psStats, x, y, player,true);
      powerCalc(true);	//turn on power
    }
  }

  if (pS)
  {
    if (pS->status != SS_BUILT)							// check its finished
    {
      pS->direction = dir;
      pS->id = ref;
      pS->status = SS_BUILT;
      buildingComplete(pS);
    }

    if (m->size > 19)									// capacity
    {
      NetGet(m, 19, i);

      switch (pS->pStructureType->type)				// current capacity
      {
        case REF_RESEARCH:
          cap = static_cast<uint8_t>(((RESEARCH_FACILITY*)pS->pFunctionality)->capacity);
          break;
        case REF_FACTORY:
        case REF_VTOL_FACTORY:
          //			case REF_CYBORG_FACTORY:
          cap = ((FACTORY*)pS->pFunctionality)->capacity;
          break;
        case REF_POWER_GEN:
          cap = static_cast<uint8_t>(((POWER_GEN*)pS->pFunctionality)->capacity);
          break;
        default:
          NETlogEntry("unknown upgrade error in recv struct check", 0, 0);
          cap = 0;
          break;
      }

      if (cap != i)									// compare and upgrade
      {
        switch (pS->pStructureType->type)
        {
          case REF_RESEARCH:
            //for (j = 0; (j<numStructureStats) && (asStructureStats[j].type != REF_RESEARCH_MODULE);j++);
            j = researchModuleStat;
            break;

          case REF_FACTORY:
          case REF_VTOL_FACTORY:
            //			case REF_CYBORG_FACTORY:
            //for (j = 0; (j<numStructureStats) && (asStructureStats[j].type != REF_FACTORY_MODULE);j++);
            j = factoryModuleStat;
            break;

          case REF_POWER_GEN:
            //for (j = 0; (j<numStructureStats) && (asStructureStats[j].type != REF_POWER_MODULE);j++);
            j = powerModuleStat;
            break;

          default:
            j = 0;
            ASSERT_TEXT(false,"Unknown Upgrade in structure checking!");
            return true;
            break;
        }

        i = static_cast<uint8_t>(i - cap);
        while (i > 0)
        {
          buildStructure(&asStructureStats[j], pS->x, pS->y, pS->player,false);
          if (pS && pS->status != SS_BUILT)					// check its finished again.
          {
            pS->id = ref;
            pS->status = SS_BUILT;
            buildingComplete(pS);
          }
          i = static_cast<uint8_t>(i - 1);
        }
      }
    }
  }

  return true;
}

// ////////////////////////////////////////////////////////////////////////
// ////////////////////////////////////////////////////////////////////////
// Power Checking. Send a power level check every now and again.
bool sendPowerCheck(bool now)
{
  NETMSG m;
  static uint32_t lastsent = 0;

  if (!now)
  {
    if (lastsent > gameTime)
      lastsent = 0;
    if ((gameTime - lastsent) < POWER_FREQUENCY)	// only send if not done recently.
      return true;
  }

  lastsent = gameTime;

  // ok send a power check.
  m.body[0] = static_cast<char>(selectedPlayer);

  NetAdd(m, 1, asPower[selectedPlayer]->currentPower);

  m.size = 5;
  m.type = NET_CHECK_POWER;
  return (NETbcast(&m,false));
}

bool recvPowerCheck(NETMSG* pMsg)
{
  uint32_t player, b;

  player = pMsg->body[0];
  NetGet(pMsg, 1, b);
  setPower(player, b);

  return true;
}

// ////////////////////////////////////////////////////////////////////////
// ////////////////////////////////////////////////////////////////////////
// Score
bool sendScoreCheck(void)
{
  static uint32_t lastsent = 0;
  uint32_t i;
  PLAYERSTATS stats;
  NETMSG m;

  if (lastsent > gameTime)
    lastsent = 0;
  if ((gameTime - lastsent) < SCORE_FREQUENCY)	// only send if not done recently.
    return true;
  lastsent = gameTime;

  // syncronise scores.

  // update local score
  stats = getMultiStats(selectedPlayer,true);

  stats.recentKills += stats.killsToAdd;		// add recently scored points.
  stats.totalKills += stats.killsToAdd;
  stats.recentScore += stats.scoreToAdd;
  stats.totalScore += stats.scoreToAdd;
  stats.killsToAdd = 0;
  stats.scoreToAdd = 0;

  setMultiStats(player2dpid[selectedPlayer], stats,true);	// store local version.
  setMultiStats(player2dpid[selectedPlayer], stats,false);	// send score to the ether

  // broadcast any changes in other players, but not in FRONTEND!!!
  if (titleMode != MULTIOPTION && titleMode != MULTILIMIT)
  {
    m.size = 0;
    for (i = 0; i < MAX_PLAYERS; i++)
      if (isHumanPlayer(i) && (i != selectedPlayer))
      {
        stats = getMultiStats(i,true);
        if (stats.killsToAdd || stats.scoreToAdd)
        {
          m.body[m.size] = static_cast<uint8_t>(i);
          m.size += 1;
          NetAdd(m, m.size, stats.killsToAdd);
          m.size += sizeof(stats.killsToAdd);
          NetAdd(m, m.size, stats.scoreToAdd);
          m.size += sizeof(stats.scoreToAdd);
        }
      }
    if (m.size != 0)
    {
      m.body[m.size] = ANYPLAYER;	// terminate msg.
      m.size += 1;
      m.type = NET_SCORESUBMIT;
      NETbcast(&m,false);
    }
  }

  // get global versions of scores.
  for (i = 0; i < MAX_PLAYERS; i++)
    if (isHumanPlayer(i))
      setMultiStats(player2dpid[i], getMultiStats(i,false),true);
  return true;
}

bool recvScoreSubmission(NETMSG* pMsg)
{
  uint32_t player = 0, kil, index;
  int32_t sco;
  PLAYERSTATS stats;

  // process msg, add to next score addition.
  index = 0;
  while (player != ANYPLAYER)
  {
    player = pMsg->body[index];
    index += 1;
    if (player != ANYPLAYER)
    {
      NetGet(pMsg, index, kil);
      index += sizeof(kil);
      NetGet(pMsg, index, sco);
      index += sizeof(sco);

      // do the update.
      if (player == selectedPlayer)
      {
        stats = getMultiStats(player,true);
        stats.killsToAdd += kil;
        stats.scoreToAdd += sco;
        setMultiStats(player2dpid[player], stats,true);	// store local version.
      }
    }
  }
  return true;
}

// ////////////////////////////////////////////////////////////////////////
// ////////////////////////////////////////////////////////////////////////
// Pings

uint32_t averagePing(void)
{
  uint32_t i, count, total;

  count = 0;
  total = 0;

  for (i = 0; i < MAX_PLAYERS; i++)
    if (isHumanPlayer(i))
    {
      total += ingame.PingTimes[i];
      count ++;
    }
  return total / count;
}

bool sendPing(void)
{
  NETMSG ping;
  uint32_t i;
  static uint32_t lastPing = 0;						// last time we sent a ping.
  static uint32_t lastav = 0;						// last time we updated average.

  // only ping every so often.
  if (lastPing > gameTime)
    lastPing = 0;
  if ((gameTime - lastPing) < PING_FREQUENCY)
    return true;
  lastPing = gameTime;

  /// if host, also update the average ping stat for joiners.
  if (NetPlay.bHost)
  {
    if (lastav > gameTime)
      lastav = 0;
    if ((gameTime - lastav) > AV_PING_FREQUENCY)
    {
      NETsetGameFlags(2, averagePing());
      lastav = gameTime;
    }
  }

  // before we send the ping, if any player failed to respond to the last one
  // we should re-enumerate the players.

  for (i = 0; i < MAX_PLAYERS; i++)
    if (isHumanPlayer(i) && PingSend[i] && ingame.PingTimes[i] && (i != selectedPlayer))
      //		CONPRINTF(ConsoleString,(ConsoleString,strresGetString(psStringRes,STR_MUL_RESPOND),getPlayerName(i) ));
      ingame.PingTimes[i] = PING_LIMIT;
    else if (!isHumanPlayer(i) && PingSend[i] && ingame.PingTimes[i] && (i != selectedPlayer))
      ingame.PingTimes[i] = 0;

  ping.body[0] = static_cast<char>(selectedPlayer);
  ping.body[1] = 1;
  ping.size = 2;
  ping.type = NET_PING;

  for (i = 0; i < MAX_PLAYERS; i++)
    PingSend[i] = gameTime2;//clock();
  return (NETbcast(&ping,false));
}

// accept and process incoming ping messages.
bool recvPing(NETMSG* ping)
{
  NETMSG reply;

  if (ping->body[1] == 1)									// if this is a new ping
  {
    reply.body[0] = static_cast<char>(selectedPlayer);
    reply.body[1] = 0;
    reply.size = 2;
    reply.type = NET_PING;

    NETsend(&reply, player2dpid[ping->body[0]], false);	// reply to it
  }
  else													// else it's returned, so store it.
  {
    ingame.PingTimes[ping->body[0]] = (gameTime2 - PingSend[ping->body[0]]) / 2;
    PingSend[ping->body[0]] = 0;					// note we've recvd it!
  }
  return true;
}
