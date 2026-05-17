#include "pch.h"
#include "Action.h"
#include "Base.h"						// for sending WHOLE droids.
#include "cmdDroid.h"					// command droids
#include "console.h"
#include "Droid.h"						// for droid sending and ordering.
#include "DroidDef.h"
#include "Formation.h"
#include "geometry.h"					// for formations.
#include "group.h"
#include "map.h"
#include "mapGrid.h"
#include "move.h"						// for ordering droids
#include "multijoin.h"
#include "multiplay.h"					// warzone net stuff.
#include "NetPlayStub.h"					// the netplay library.
#include "Objmem.h"
#include "Order.h"
#include "power.h"						// for powercalculated
#include "Stats.h"

#define ANYPLAYER	99
#define UNKNOWN		99

std::vector<DROID*> tempDroidList;

// ////////////////////////////////////////////////////////////////////////////
// External Stuff.
extern DROID_ORDER chooseOrderLoc(DROID* psDroid, uint32_t x, uint32_t y);
extern DROID_ORDER chooseOrderObj(DROID* psDroid, BASE_OBJECT* psObj);

// ////////////////////////////////////////////////////////////////////////////
// Local Prototypes

bool sendVtolRearm(DROID* psDroid, STRUCTURE* psStruct, uint8_t chosen);
bool recvVtolRearm(NETMSG* pMsg);

bool sendDroidSecondary(DROID* psDroid, SECONDARY_ORDER sec, SECONDARY_STATE state);
bool recvDroidSecondary(NETMSG* pMsg);

//BOOL		SendSingleDroidWaypoint(DROID *psDroid, UDWORD x,UDWORD y);
//BOOL		SendDroidWaypoint	(uint8_t player,UDWORD	x, UDWORD y);
//BOOL		recvDroidWaypoint	(NETMSG *pMsg);

bool SendDroidMove(DROID* pDroid, uint32_t x, uint32_t y, bool bFormation);
bool recvDroidMove(NETMSG* pMsg);
bool SendDroid(DROID_TEMPLATE* pTemplate, uint32_t x, uint32_t y, uint8_t player, uint32_t id);
bool recvDroid(NETMSG* pMsg);
bool SendDroidInfo(DROID* pDroid, DROID_ORDER order, uint32_t x, uint32_t y, BASE_OBJECT* psObj);
bool recvDroidInfo(NETMSG* pMsg);
bool SendGroupOrderSelected(uint8_t player, uint32_t x, uint32_t y, BASE_OBJECT* psObj);
bool SendGroupOrderGroup(DROID_GROUP* psGroup, DROID_ORDER order, uint32_t x, uint32_t y, BASE_OBJECT* psObj);
bool SendCmdGroup(DROID_GROUP* group, uint16_t x, uint16_t y, BASE_OBJECT* psObj);
bool recvGroupOrder(NETMSG* pMsg);
static void ProcessDroidOrder(DROID* psDroid, DROID_ORDER order, uint32_t x, uint32_t y, OBJECT_TYPE desttype, uint32_t destid);
bool SendDestroyDroid(DROID* pD);
bool recvDestroyDroid(NETMSG* pMsg);
bool sendWholeDroid(DROID* pD, DPID dest);
bool receiveWholeDroid(NETMSG* pMsg);
bool sendRequestDroid(uint32_t droidId);
bool recvRequestDroid(NETMSG* pMsg);

// ////////////////////////////////////////////////////////////////////////////
// Command Droids.

// sod em.

// ////////////////////////////////////////////////////////////////////////////
// vtol bits.
// happy vtol = vtol ready to go back to attack.
bool sendHappyVtol(DROID* psDroid)
{
  NETMSG m;

  if (!myResponsibility(psDroid->player))
    return false;

  NetAdd(m, 0, psDroid->player);
  NetAdd(m, 1, psDroid->id);
  m.size = 5;
  m.type = NET_VTOL;

  return NETbcast(&m, false);
}

bool recvHappyVtol(NETMSG* pMsg)
{
  DROID* pD;
  uint8_t player;
  uint32_t id;

  NetGet(pMsg, 0, player);
  NetGet(pMsg, 1, id);

  if (!IdToDroid(id, player, &pD))			//find droid.
    return false;

  pD->sMove.iAttackRuns = 0;						// finish it for next time round.
  pD->body = pD->originalBody;
  pD->asWeaps[0].ammo = asWeaponStats[pD->asWeaps[0].nStat].numRounds;
  pD->asWeaps[0].lastFired = 0;

  return true;
}

// vtol now needs to return to rearm.
bool sendVtolRearm(DROID* psDroid, STRUCTURE* psStruct, uint8_t chosen)
{
  NETMSG msg;
  uint32_t blank = 0;

  if (!myResponsibility(psDroid->player))
    return false;

  NetAddByte(msg, 0, (psDroid->player));
  NetAdd(msg, 1, psDroid->id);
  NetAdd(msg, 5, chosen);
  if (psStruct)
    NetAdd(msg, 6, psStruct->id);
  else
    NetAdd(msg, 6, blank);

  uint8_t byte = static_cast<uint8_t>(psDroid->sMove.iAttackRuns);
  NetAdd(msg, 10, byte);
  byte = static_cast<uint8_t>(psDroid->asWeaps[0].ammo);
  NetAdd(msg, 11, byte);

  msg.size = 12;
  msg.type = NET_VTOLREARM;
  return true;
}

// this is a complete rip from recvvtolrearm
bool recvVtolRearm(NETMSG* pMsg)
{
  DROID* psDroid;
  uint8_t player, chosen, aruns, amm;
  uint32_t id, ids;
  STRUCTURE* psStruct = nullptr;

  NetGet(pMsg, 0, player);
  NetGet(pMsg, 1, id);
  NetGet(pMsg, 5, chosen);
  NetGet(pMsg, 6, ids);

  NetGet(pMsg, 10, aruns);
  NetGet(pMsg, 11, amm);

  if (!IdToDroid(id, player, &psDroid))			//find droid.
    return false;

  if (ids)										// find rearm pad.
  {
    psStruct = IdToStruct(id, psDroid->player);
    if (!psStruct)
      return false;
    psDroid->psBaseStruct = psStruct;
  }

  psDroid->sMove.iAttackRuns = aruns;
  psDroid->asWeaps[0].ammo = amm;

  turnOffMultiMsg(true);
  switch (chosen)
  {
    case 1:
      psDroid->order = DORDER_NONE;
      orderDroidObj(psDroid, DORDER_REARM, (BASE_OBJECT*)psStruct);
      break;
    case 2:
      actionDroidObj(psDroid, DACTION_MOVETOREARM, (BASE_OBJECT*)psStruct);
      break;
    case 3:
      orderDroid(psDroid, DORDER_RTB);
      break;
    default:
      break;
  }
  turnOffMultiMsg(false);

  return true;
}

// ////////////////////////////////////////////////////////////////////////////
// Secondary Orders.

// send
bool sendDroidSecondary(DROID* psDroid, SECONDARY_ORDER sec, SECONDARY_STATE state)
{
  NETMSG m;

  NetAdd(m, 0, psDroid->id);
  NetAdd(m, 4, sec);
  NetAdd(m, 8, state);
  m.body[12] = static_cast<char>(psDroid->player);

  m.size = 13;
  m.type = NET_SECONDARY;
  return NETbcast(&m, false);
}

// recv
bool recvDroidSecondary(NETMSG* pMsg)
{
  DROID* psDroid;
  SECONDARY_ORDER sec;
  SECONDARY_STATE state;
  uint32_t id, player;

  NetGet(pMsg, 0, id);
  NetGet(pMsg, 4, sec);
  NetGet(pMsg, 8, state);
  player = pMsg->body[12];

  if (!IdToDroid(id, player, &psDroid))		//find droid.
    return false;
  turnOffMultiMsg(true);
  secondarySetState(psDroid, sec, state);	// set order
  turnOffMultiMsg(false);

  return true;
}

bool sendDroidSecondaryAll(DROID* psDroid)
{
  NETMSG m;

  NetAdd(m, 0, psDroid->id);
  NetAdd(m, 4, psDroid->secondaryOrder);
  m.body[8] = static_cast<char>(psDroid->player);

  m.size = 9;
  m.type = NET_SECONDARY_ALL;
  return NETbcast(&m, false);
}

bool recvDroidSecondaryAll(NETMSG* pMsg)
{
  DROID* psDroid;
  uint32_t id, player, sorder;

  NetGet(pMsg, 0, id);
  NetGet(pMsg, 4, sorder);
  player = pMsg->body[8];

  if (!IdToDroid(id, player, &psDroid))		//find droid.
    return false;

  if (psDroid)
    psDroid->secondaryOrder = sorder;

  return true;
}

bool sendDroidEmbark(DROID* psDroid)
{
  NETMSG m;

  NetAdd(m, 0, psDroid->id);
  m.body[4] = static_cast<char>(psDroid->player);

  m.size = 5;
  m.type = NET_DROIDEMBARK;

  return NETbcast(&m, false);
}

bool recvDroidEmbark(NETMSG* pMsg)
{
  DROID* psDroid;
  uint32_t id, player;

  NetGet(pMsg, 0, id);
  player = pMsg->body[4];

  if (!IdToDroid(id, player, &psDroid))		//find droid.
    return false;

  if (psDroid)
  {
    //take it out of the world without destroying it
    droidRemove(psDroid, apsDroidLists);
    //init the order for when disembark
    psDroid->order = DORDER_NONE;
    psDroid->psTarget = nullptr;
    psDroid->psTarStats = nullptr;
  }

  return true;
}

bool sendDroidDisEmbark(DROID* psDroid)
{
  NETMSG m;

  NetAdd(m, 0, psDroid->id);
  NetAdd(m, 4, psDroid->x);
  NetAdd(m, 6, psDroid->y);
  m.body[8] = static_cast<char>(psDroid->player);

  m.size = 9;
  m.type = NET_DROIDDISEMBARK;

  return NETbcast(&m, false);
}

bool recvDroidDisEmbark(NETMSG* pMsg)
{
  DROID* psDroid;
  uint32_t id, player;
  uint16_t x, y;

  NetGet(pMsg, 0, id);
  NetGet(pMsg, 4, x);
  NetGet(pMsg, 6, y);
  player = pMsg->body[8];

  if (!IdToDroid(id, player, &psDroid))		//find droid.
    return false;

  if (psDroid)
  {
    //add it back into the world at the x/y
    psDroid->x = x;
    psDroid->y = y;
    updateDroidOrientation(psDroid);
    //initialise the movement data
    initDroidMovement(psDroid);
    //reset droid orders
    orderDroid(psDroid, DORDER_STOP);
    gridAddObject((BASE_OBJECT*)psDroid);
    psDroid->cluster = 0;
    addDroid(psDroid, apsDroidLists);
  }

  return true;
}

// ////////////////////////////////////////////////////////////////////////////
// ////////////////////////////////////////////////////////////////////////////
// Waypoints

// send

/*
// occasionally need to send non seleceted waypoints.
BOOL SendSingleDroidWaypoint(DROID *psDroid, UDWORD x,UDWORD y)
{
  NETMSG m;
  UDWORD	count =1;
  NetAdd(m,0,(psDroid->player));			// player
  NetAdd(m,1,x);							// waypoint x
  NetAdd(m,5,y);							// waypoint y
  NetAdd(m,9,count);
  NetAdd(m,13,psDroid->id);
  m.type = NET_WAYPOINT;
  m.size =17;
  return NETbcast(m,FALSE);
}

BOOL SendDroidWaypoint	(uint8_t player,UDWORD	x, UDWORD y)
{
  NETMSG	m;
  UDWORD	count=0;
  NetAdd(m,0,player);				// player
  NetAdd(m,1,x);					// waypoint x
  NetAdd(m,5,y);					// waypoint y
  m.size = 13;
  m.type = NET_WAYPOINT;

  // find each droid under instruction
  for(DROID* psCurr : apsDroidLists[player])
  {
    if (psCurr->selected)
    {
      NetAdd(m,m.size,psCurr->id);
      count++;
      m.size += 4;
    }
  }
  NetAdd(m,9,count);

  if(count>0)
  {
    return NETbcast(m,FALSE);
  }
  else
  {
    return TRUE;
  }
}

// recv
BOOL recvDroidWaypoint(NETMSG *pMsg)
{
  uint8_t	play;
  UDWORD	x,y,count,i,id;
  DROID	*psDroid;
  FORMATION	*psFormation=NULL;
  DROID		*psPrev=NULL;

  NetGet(pMsg,0,play);
  NetGet(pMsg,1,x);
  NetGet(pMsg,5,y);
  NetGet(pMsg,9,count);

  for(i=0;i<count;i++)
  {
    NetGet(pMsg,13+(i*4),id);			// get droid id.
    if(!IdToDroid(id,play,&psDroid))	//find droid.
    {
      sendRequestDroid(id);			// request it.
      return FALSE;
    }

    turnOffMultiMsg(TRUE);
    orderAddWayPoint(psDroid,x,y);		// add waypoint to that droid.
    turnOffMultiMsg(FALSE);
  }
  return TRUE;
}

*/

// ////////////////////////////////////////////////////////////////////////////
// ////////////////////////////////////////////////////////////////////////////
// Droids

// posibly Send an updated droid movement order.
bool SendDroidMove(DROID* pDroid, uint32_t x, uint32_t y, bool bFormation)
{
  NETMSG m;
  bool sendit = true;								// wether or not to send
  bool allow = true;								// wether or not to allow the move to proceed.

  switch (pDroid->action)							// look at the action. Some actions shouldn't be sent. 
  {
    case DACTION_NONE:
      sendit = false;							// don't send if no action is taking place
      break;
    default:
      sendit = true;
      break;
  }

  switch (pDroid->order)							// next look at the order. 
  {
    case DORDER_MOVE:
      sendit = false;							// dont bother sending if the order is just a move
      break;
    default:
      break;
  }

  if (!myResponsibility(pDroid->player))			// we may not be responsible, find out.
  {
    allow = false;
    sendit = false;
  }

  if (sendit)										// send the mesg if required.
  {
    NetAdd(m, 0, pDroid->id);						//droid to move
    NetAdd(m, 4, x);								//x pos
    NetAdd(m, 8, y);								//y pos
    NetAddByte(m, 12, pDroid->player);//owner of droid(for speed!)
    NetAddByte(m, 13, bFormation);    //use a formation?
    m.size = 14;
    m.type = NET_DROIDMOVE;
    NETbcast(&m, false);
  }
  return allow;
}

// recv and updated droid position
bool recvDroidMove(NETMSG* m)
{
  uint32_t player, id, x, y;
  DROID* psDroid;
  uint8_t bFormation;

  NetGet(m, 0, id);
  NetGet(m, 4, x);
  NetGet(m, 8, y);
  player = m->body[12];
  NetGet(m, 13, bFormation);

  if (!(IdToDroid(id, player, &psDroid)))			// find the droid
  {
    sendRequestDroid(id);						// if we can't find it, ask for it!
    return true;
  }

  turnOffMultiMsg(true);
  if (bFormation)
    moveDroidTo(psDroid, x, y);						// do the move
  else
    moveDroidToNoFormation(psDroid, x, y);			// move, no form...
  turnOffMultiMsg(false);

  return true;
}

// ////////////////////////////////////////////////////////////////////////////
// Send a new Droid to the other players
bool SendDroid(DROID_TEMPLATE* pTemplate, uint32_t x, uint32_t y, uint8_t player, uint32_t id)
{
  NETMSG m;

  //	if( ingame.localJoiningInProgress &&  (game.type != DMATCH) )
  if (ingame.localJoiningInProgress)
    return true;								// dont send other droids during campaign setup.

  if (!myResponsibility(player))					// only send the droid if we are responsible
    return false;								// dont' build if we are not responsible.

  NetAdd(m, 0, player);						//ok since <255  players!
  NetAdd(m, 1, x);									//x pos of new droid
  NetAdd(m, 5, y);									//y pos of new droid
  NetAdd(m, 9, id);									//id of droid to create

  if (powerCalculated)
    m.body[13] = 1;
  else
    m.body[13] = 0;

  // new version
  NetAdd(m, 14, pTemplate->multiPlayerID);
  m.size = 14 + sizeof(pTemplate->multiPlayerID);

  m.type = NET_DROID;
  NETbcast(&m, false);						// send it.
  return true;
}

// ////////////////////////////////////////////////////////////////////////////
// receive droid creation information from other players
bool recvDroid(NETMSG* m)
{
  DROID_TEMPLATE* pT;
  uint32_t x, y, id;
  uint32_t player;
  uint32_t targetRef;
  DROID* d;

  player = m->body[0];
  NetGet(m, 1, x);									// new droids x position
  NetGet(m, 5, y);									// new droids y position
  NetGet(m, 9, id);									// droid to build's id.

  NetGet(m, 14, targetRef);

  pT = IdToTemplate(targetRef, player);

  if (!pT)
  {
    NETlogEntry("Couldn't find template to build recvd droid. val = player", 0, player);
    DebugTrace("Couldn't find template to build recvd droid");
    sendRequestDroid(id);						// request the droid instead.
    return false;
  }

  if (m->body[13] != 0)
    if (!usePower(player, pT->powerPoints))// take the power.
      //			DBCONPRINTF(ConsoleString,(ConsoleString,"MULTIPLAYER: not enough power to build remote droid."));
      NETlogEntry("not enough power to build recvd droid, val=player", 0, player);
  // build anyway..
  //			return FALSE;

  turnOffMultiMsg(true);
  d = buildDroid(pT, x, y, player, false);			// create that droid on this machine.
  turnOffMultiMsg(false);

  if (d)
  {
    d->id = id;
    addDroid(d, apsDroidLists);					// put droid in world
  }
  else
  {
    DBCONPRINTF(ConsoleString, (ConsoleString, "MULTIPLAYER: Couldn't build a remote droid, relying on checking to resync"));
    return false;
  }

  return (true);
}

// ////////////////////////////////////////////////////////////////////////////
// Droid Group/selection orders. 
// minimises comms by sending orders for whole groups, rather than each droid

bool SendCmdGroup(DROID_GROUP* psGroup, uint16_t x, uint16_t y, BASE_OBJECT* psObj)
{
  //NETMSG	m;
  //DROID	*pDroid;
  //USHORT	droidcount=0;

  UNUSEDPARAMETER(psObj);
  UNUSEDPARAMETER(x);
  UNUSEDPARAMETER(y);
  UNUSEDPARAMETER(psGroup);

  return false;	//doesnt fukin work. return FALSE and use other msgs to cope with this (about 2 packet overhead)
  /*
    if (psObj == NULL)							//it's a position order
    {
      NetAdd(m,0,x);
      NetAdd(m,4,y);
      m.body[8] = 0;							// subtype flag
    }
    else										// it's a object order
    {
      NetAdd(m,0, psObj->id);
      NetAdd(m,4, psObj->type);
      m.body[8]=1;							// subtype flag
    }
    m.body[10]=1;		//  a cmd order.
    m.size=12;
  
    for (pDroid = psGroup->psList; pDroid; pDroid=pDroid->psGrpNext)
    {
  
      if (!orderState(pDroid, DORDER_RTR))	// CHANGE THIS BIT WHEN REQD!!!
      {
        NetAdd(m,m.size,pDroid->id);
        m.size += sizeof(UDWORD);
        droidcount ++;
      }
    }
  
    if( droidcount > 0	) 							// return TRUE if it's worth using.
    {
      NetAdd(m,9,droidcount);						// note how many in this message.
      m.type = NET_GROUPORDER;					// send it
      NETbcast(&m,FALSE);
      return TRUE;
    }
    else
    {
      return FALSE;								// didn't bother using it, so return false, to allow individiual orders.
    }
  */
}

bool SendGroupOrderSelected(uint8_t player, uint32_t x, uint32_t y, BASE_OBJECT* psObj)
{
  NETMSG m;
  USHORT droidcount = 0;

  if (psObj == nullptr)							//it's a position order
  {
    NetAdd(m, 0, x);
    NetAdd(m, 4, y);
    m.body[8] = 0;							// subtype flag
  }
  else										// it's a object order
  {
    NetAdd(m, 0, psObj->id);
    NetAdd(m, 4, psObj->type);
    m.body[8] = 1;							// subtype flag
  }
  m.body[10] = 0;		// not a cmd order.

  m.body[12] = UNKNOWN;	// set the order.

  m.size = 13;

  //now add the list of droid id's to order

  for (DROID* pDroid : apsDroidLists[player])
    if (pDroid->selected)
    {
      NetAdd(m, m.size, pDroid->id);
      m.size += sizeof(uint32_t);
      droidcount++;
    }

  if (droidcount > 1) 							// return TRUE if it's worth using. 
  {
    NetAdd(m, 9, droidcount);						// note how many in this message.
    m.type = NET_GROUPORDER;					// send it
    NETbcast(&m, false);
    return true;
  }
  // didn't bother using it, so return false, to allow individiual orders.
  return false;
}

bool SendGroupOrderGroup(DROID_GROUP* psGroup, DROID_ORDER order, uint32_t x, uint32_t y, BASE_OBJECT* psObj)
{
  NETMSG m;
  DROID* pDroid;
  USHORT droidcount = 0;

  if (psObj == nullptr)							//it's a position order
  {
    NetAdd(m, 0, x);
    NetAdd(m, 4, y);
    m.body[8] = 0;							// subtype flag
  }
  else										// it's a object order
  {
    NetAdd(m, 0, psObj->id);
    NetAdd(m, 4, psObj->type);
    m.body[8] = 1;							// subtype flag
  }

  // check this!!!!!
  m.body[10] = 0;		// not a cmd order.

  m.body[12] = order;	// set the order.

  m.size = 13;

  //now add the list of droid id's to order

  for (pDroid = psGroup->psList; pDroid; pDroid = pDroid->psGrpNext)
  {
    NetAdd(m, m.size, pDroid->id);
    m.size += sizeof(uint32_t);
    droidcount++;
  }

  NetAdd(m, 9, droidcount);						// note how many in this message.
  m.type = NET_GROUPORDER;					// send it
  NETbcast(&m, false);
  return true;
}

// ////////////////////////////////////////////////////////////////////////////
// receive a group order.
bool recvGroupOrder(NETMSG* pMsg)
{
  uint32_t x, y, id, destid;
  DROID* psDroid = nullptr;
  OBJECT_TYPE desttype;
  USHORT droidcount;

  //	DROID		*psPrev = NULL;	// fomation vars.
  //	FORMATION	*psFormation = NULL;
  bool bCmdOr = false;
  DROID_ORDER order;

  bCmdOr = pMsg->body[10];

  order = static_cast<DROID_ORDER>(pMsg->body[12]);

  NetGet(pMsg, 9, droidcount);
  if (pMsg->body[8] == 1)											// it's target is an object
  {
    NetGet(pMsg, 0, destid);
    NetGet(pMsg, 4, desttype);
    x = 0;
    y = 0;
  }
  else															// it's target is a position
  {
    NetGet(pMsg, 0, x);											// x coord
    NetGet(pMsg, 4, y);											// y coord
    destid = 0;
    desttype = static_cast<OBJECT_TYPE>(0);
  }

  // for each droid
  for (droidcount; droidcount > 0; droidcount--)
  {
    NetGet(pMsg, 13 + ((droidcount - 1) * sizeof(uint32_t)), id);
    IdToDroid(id, ANYPLAYER, &psDroid);							// find the droid
    if (psDroid == nullptr)
    {
      sendRequestDroid(id);									//droid not found, request it.
      return (false);
    }

    if (!bCmdOr)
      if ((psDroid->droidType != DROID_COMMAND) && (psDroid->psGroup != nullptr) && (psDroid->psGroup->type == GT_COMMAND))
        grpLeave(psDroid->psGroup, psDroid);

    ProcessDroidOrder(psDroid, order, x, y, desttype, destid);		// process the order.

    // no need to do formation stuff anymore.
  }
  return true;
}

// ////////////////////////////////////////////////////////////////////////////
// Droid update information
bool SendDroidInfo(DROID* psDroid, DROID_ORDER order, uint32_t x, uint32_t y, BASE_OBJECT* psObj)
{
  NETMSG m;

  if (!myResponsibility(psDroid->player))
    return true;

  NetAdd(m, 0, psDroid->id);
  NetAdd(m, 4, order);

  if ((x == 0) && (y == 0) && (psObj == nullptr))
  {
    NetAdd(m, 8, x);	//note: x,y not needed
    NetAdd(m, 12, y);
    m.body[16] = 2;
  }
  else if (psObj == nullptr)											//it's a position order
  {
    NetAdd(m, 8, x);
    NetAdd(m, 12, y);
    m.body[16] = 0;												// subtype flag
  }
  else															// it's a object order
  {
    NetAdd(m, 8, psObj->id);
    NetAdd(m, 12, psObj->type);
    m.body[16] = 1;												// subtype flag
  }

  m.size = (4 * (sizeof(uint32_t))) + 1;
  m.type = NET_DROIDINFO;											// set the type
  return (NETbcast(&m, false));										// send it.
}

// ////////////////////////////////////////////////////////////////////////////
// receive droid information form other players. 
bool recvDroidInfo(NETMSG* pMsg)
{
  uint32_t x, y, id, destid;
  DROID_ORDER order;
  DROID* psDroid = nullptr;
  OBJECT_TYPE desttype;

  NetGet(pMsg, 0, id);												//droid's id
  NetGet(pMsg, 4, order);											//droid's order

  if (!IdToDroid(id, ANYPLAYER, &psDroid))
  {
    sendRequestDroid(id);										//droid not found, request it.
    return (false);
  }

  // now process the actual order..
  if (pMsg->body[16] == 2)
  {
    turnOffMultiMsg(true);
    orderDroid(psDroid, order);
    turnOffMultiMsg(false);
  }
  else if (pMsg->body[16] == 1)											// it's an object order
  {
    NetGet(pMsg, 8, destid);
    NetGet(pMsg, 12, desttype);
    ProcessDroidOrder(psDroid, order, 0, 0, desttype, destid);
  }
  else															// it's a position order
  {
    NetGet(pMsg, 8, x);											// x coord
    NetGet(pMsg, 12, y);											// y coord
    ProcessDroidOrder(psDroid, order, x, y, static_cast<OBJECT_TYPE>(0), 0);
  }
  return true;
}

// ////////////////////////////////////////////////////////////////////////////
// process droid order
static void ProcessDroidOrder(DROID* psDroid, DROID_ORDER order, uint32_t x, uint32_t y, OBJECT_TYPE desttype, uint32_t destid)
{
  uint32_t i;
  DROID* pD;
  STRUCTURE* pS;
  FEATURE* pF;
  BASE_OBJECT* psObj = nullptr;

  if (destid == 0 && desttype == 0)							// target is a location
  {
    if (fabs(psDroid->x - x) < (TILE_UNITS / 2) && fabs(psDroid->y - y) < (TILE_UNITS / 2))		// don't bother if close.
      return;

    if (order == UNKNOWN)	// get the order to do if we didn't specify it.
      order = chooseOrderLoc(psDroid, x, y);

    turnOffMultiMsg(true);
    orderDroidLoc(psDroid, order, x, y);
    turnOffMultiMsg(false);
  }
  else													//  target is object 
  {
    switch (desttype)
    {
      case OBJ_DROID:
        psObj = nullptr;
        for (i = 0; i < MAX_PLAYERS && !psObj; i++)
        {
          pD = nullptr;
          for (DROID* pDsearch : apsDroidLists[i])
          {
            if (pDsearch->id == destid) { pD = pDsearch; break; }
          }
          if (pD)
            psObj = (BASE_OBJECT*)pD;
        }
        break;

      case OBJ_STRUCTURE:
        psObj = nullptr;
        pS = IdToStruct(destid, ANYPLAYER);
        if (pS)
          psObj = (BASE_OBJECT*)pS;
        break;

      case OBJ_FEATURE:
        psObj = nullptr;
        pF = IdToFeature(destid, ANYPLAYER);
        if (pF)
          psObj = (BASE_OBJECT*)pF;
        break;

      case OBJ_BULLET:												// shouldn't be getting this! 
        Fatal("multibot: order specified destination as a bullet. what am i to do??");
        break;

      default: Fatal("unknown object type");
    }

    if (!psObj)													// failed to find it;
      return;

    // if we didn't sepcify an order, then make one..
    if (order == UNKNOWN)	// get the order to do if we didn't specify it.
      order = chooseOrderObj(psDroid, psObj);

    turnOffMultiMsg(true);
    orderDroidObj(psDroid, order, psObj);
    turnOffMultiMsg(false);
  }
}

// ////////////////////////////////////////////////////////////////////////////
// Inform other players that a droid has been destroyed

bool SendDestroyDroid(DROID* pD)
{
  NETMSG m;

  NetAdd(m, 0, pD->id);								// id of the droid to be destroyed
  m.size = sizeof(uint32_t);
  m.type = NET_DROIDDEST;

  return (NETbcast(&m, true));						//guaranteed msg?????
}

// ////////////////////////////////////////////////////////////////////////////
// Accept a droid which was destroyed on another machine
bool recvDestroyDroid(NETMSG* pMsg)
{
  DROID* pD;
  uint32_t r;

  NetGet(pMsg, 0, r);								// get the id of the droid.
  if (IdToDroid(r, ANYPLAYER, &pD))
  {
    if (!pD->died)
    {
      turnOffMultiMsg(true);
      destroyDroid(pD);						// remove the droid recvd from the remote players machine.
      turnOffMultiMsg(false);
    }
    return (true);
  }
  return false;
}

// ////////////////////////////////////////////////////////////////////////////
// ////////////////////////////////////////////////////////////////////////////
// stuff for sending the WHOLE of a droid!
bool sendWholeDroid(DROID* pD, DPID dest)
{
  NETMSG m;
  uint32_t sizecount = 0;
  uint32_t noTarget = 0;
  int32_t asParts[DROID_MAXCOMP] = {0};
  uint32_t asWeaps[DROID_MAXWEAPS];

  if (pD->asWeaps[0].nStat > 0)									// build some bits for the template.
    asWeaps[0] = pD->asWeaps[0].nStat;
  else
    asWeaps[0] = 0;

  asParts[COMP_BODY - 1] = pD->asBits[COMP_BODY - 1].nStat;		//allocate the components
  asParts[COMP_BRAIN - 1] = pD->asBits[COMP_BRAIN - 1].nStat;
  asParts[COMP_PROPULSION - 1] = pD->asBits[COMP_PROPULSION - 1].nStat;
  asParts[COMP_SENSOR - 1] = pD->asBits[COMP_SENSOR - 1].nStat;
  asParts[COMP_ECM - 1] = pD->asBits[COMP_ECM - 1].nStat;
  asParts[COMP_REPAIRUNIT - 1] = pD->asBits[COMP_REPAIRUNIT - 1].nStat;
  asParts[COMP_CONSTRUCT - 1] = pD->asBits[COMP_CONSTRUCT - 1].nStat;
  asParts[COMP_WEAPON - 1] = pD->asBits[COMP_WEAPON - 1].nStat;
  NetAdd(m, sizecount, asParts);
  sizecount += sizeof(asParts);
  NetAdd(m, sizecount, asWeaps);
  sizecount += sizeof(asWeaps);			// to build a template.

  NetAdd(m, sizecount, pD->x);
  sizecount += sizeof(pD->x);
  NetAdd(m, sizecount, pD->y);
  sizecount += sizeof(pD->y);
  NetAdd(m, sizecount, pD->z);
  sizecount += sizeof(pD->z);
  NetAdd(m, sizecount, pD->player);
  sizecount += sizeof(pD->player);

  NetAddSt(m, sizecount, pD->aName);
  const uint32_t droidNameLength = static_cast<uint32_t>(strlen(pD->aName));
  sizecount += droidNameLength + 1;

  // that's enough to build a template, now the specific stuff!
  NetAdd(m, sizecount, pD->id);
  sizecount += sizeof(pD->id);

  NetAdd(m, sizecount, pD->NameVersion);
  sizecount += sizeof(pD->NameVersion);
  NetAdd(m, sizecount, pD->droidType);
  sizecount += sizeof(pD->droidType);

  NetAdd(m, sizecount, pD->direction);
  sizecount += sizeof(pD->direction);
  NetAdd(m, sizecount, pD->pitch);
  sizecount += sizeof(pD->pitch);
  NetAdd(m, sizecount, pD->roll);
  sizecount += sizeof(pD->roll);
  NetAdd(m, sizecount, pD->visible);
  sizecount += sizeof(pD->visible);
  NetAdd(m, sizecount, pD->inFire);
  sizecount += sizeof(pD->inFire);
  NetAdd(m, sizecount, pD->burnDamage);
  sizecount += sizeof(pD->burnDamage);

  NetAdd(m, sizecount, pD->body);
  sizecount += sizeof(pD->body);
  NetAdd(m, sizecount, pD->secondaryOrder);
  sizecount += sizeof(pD->secondaryOrder);
  NetAdd(m, sizecount, pD->order);
  sizecount += sizeof(pD->order);
  NetAdd(m, sizecount, pD->orderX);
  sizecount += sizeof(pD->orderX);
  NetAdd(m, sizecount, pD->orderY);
  sizecount += sizeof(pD->orderY);
  NetAdd(m, sizecount, pD->orderX2);
  sizecount += sizeof(pD->orderX2);
  NetAdd(m, sizecount, pD->orderY2);
  sizecount += sizeof(pD->orderY2);

  if (pD->psTarget)
  {
    NetAdd(m, sizecount, pD->psTarget->id);
    sizecount += sizeof(pD->psTarget->id);
  }
  else
  {
    NetAdd(m, sizecount, noTarget);
    sizecount += sizeof(noTarget);
  }

  if (pD->psTarStats)
  {
    NetAdd(m, sizecount, pD->psTarStats->ref);
    sizecount += sizeof(pD->psTarStats->ref);
  }
  else
  {
    NetAdd(m, sizecount, noTarget);
    sizecount += sizeof(noTarget);
  }

  m.type = NET_WHOLEDROID;
  m.size = static_cast<uint16_t>(sizecount);
  return NETsend(&m, dest, false);
}

// ////////////////////////////////////////////////////////////////////////////
// receive a whole droid!!!!
bool receiveWholeDroid(NETMSG* m)
{
  uint32_t sizecount = 0;
  DROID_TEMPLATE dt;
  DROID* pD,* existingdroid;
  //	BOOL			temp= FALSE;

  //UDWORD x,y,z,id;
  uint16_t x, y, z;
  uint32_t id;
  uint8_t player;

  // get the stuff
  NetGet(m, sizecount, dt.asParts);
  sizecount += sizeof(dt.asParts);		// build a template
  //	NetGet(m,sizecount,dt.powerPoints);			sizecount+=sizeof(dt.powerPoints);	
  NetGet(m, sizecount, dt.asWeaps);
  sizecount += sizeof(dt.asWeaps);
  NetGet(m, sizecount, x);
  sizecount += sizeof(x);				// edit it.
  NetGet(m, sizecount, y);
  sizecount += sizeof(y);
  NetGet(m, sizecount, z);
  sizecount += sizeof(z);
  NetGet(m, sizecount, player);
  sizecount += sizeof(player);

  dt.pName = (CHAR*)&dt.aName;
  strncpy(dt.aName, &(m->body[sizecount]), DROID_MAXNAME - 1);
  dt.aName[DROID_MAXNAME - 1] = 0;		// just in case.
  const uint32_t templateNameLength = static_cast<uint32_t>(strlen(dt.pName));
  sizecount += templateNameLength + 1;		// name is pointed at directly into the buffer.

  if (dt.asWeaps[0] == 0)
    dt.numWeaps = 0;
  else
    dt.numWeaps = 1;
  dt.powerPoints = calcTemplatePower(&dt);

  NetGet(m, sizecount, id);
  sizecount += sizeof(id);

  if (IdToDroid(id, ANYPLAYER, &existingdroid))// if a droid of id already exists then go no further.
    return false;

  // could do usepower , but we usually do this in an emergency, so leave it!
  turnOffMultiMsg(true);
  pD = buildDroid(&dt, x, y, player, false);			// make a droid
  turnOffMultiMsg(false);

  if (!pD)										// failed to build it, give up.
    return false;

  // now the instance specific stuff.
  pD->id = id;
  pD->x = x;									//correct builddroid to use exact pos, not tile center
  pD->y = y;
  pD->z = z;

  NetGet(m, sizecount, pD->NameVersion);
  sizecount += sizeof(pD->NameVersion);
  NetGet(m, sizecount, pD->droidType);
  sizecount += sizeof(pD->droidType);

  NetGet(m, sizecount, pD->direction);
  sizecount += sizeof(pD->direction);
  NetGet(m, sizecount, pD->pitch);
  sizecount += sizeof(pD->pitch);
  NetGet(m, sizecount, pD->roll);
  sizecount += sizeof(pD->roll);

  NetGet(m, sizecount, pD->visible);
  sizecount += sizeof(pD->visible);
  NetGet(m, sizecount, pD->inFire);
  sizecount += sizeof(pD->inFire);
  NetGet(m, sizecount, pD->burnDamage);
  sizecount += sizeof(pD->burnDamage);

  NetGet(m, sizecount, pD->body);
  sizecount += sizeof(pD->body);

  NetGet(m, sizecount, pD->secondaryOrder);
  sizecount += sizeof(pD->secondaryOrder);

  if (ingame.localJoiningInProgress)
  {
    NetGet(m, sizecount, pD->order);
    sizecount += sizeof(pD->order);		// processed laater
    NetGet(m, sizecount, pD->orderX);
    sizecount += sizeof(pD->orderX);		//later!
    NetGet(m, sizecount, pD->orderY);
    sizecount += sizeof(pD->orderY);		//later!
    NetGet(m, sizecount, pD->orderX2);
    sizecount += sizeof(pD->orderX2);
    NetGet(m, sizecount, pD->orderY2);
    sizecount += sizeof(pD->orderY2);

    NetGet(m, sizecount, pD->psTarget);
    sizecount += sizeof(pD->psTarget);	//later!
    NetGet(m, sizecount, pD->psTarStats);
    sizecount += sizeof(pD->psTarStats);	//later!

    //store the droid for later.
    tempDroidList.push_back(pD);
  }
  else							//don't bother setting the orders. they'll update sooner or later anywho. 
  {
    pD->order = 0;
    pD->orderX = 0;
    pD->orderY = 0;

    pD->psTarget = nullptr;
    pD->psTarStats = nullptr;

    addDroid(pD, apsDroidLists);
  }

  return true;
}

// ////////////////////////////////////////////////////////////////////////////
// ////////////////////////////////////////////////////////////////////////////
// Functions for cases where a machine receives a netmessage about a certain 
// droid. The droid is unknown, so the machine uses tese functions in order to
// find out about it.
bool sendRequestDroid(uint32_t droidId)
{
  NETMSG msg;

  if (ingame.localJoiningInProgress)		// dont worry if still joining. 
    return false;

  NetAdd(msg, 0, droidId);
  NetAdd(msg, 4, player2dpid[selectedPlayer]);

  DebugTrace("multibot: unknown droid {} requesting info\n", droidId);

  msg.type = NET_REQUESTDROID;
  msg.size = sizeof(DPID) + sizeof(uint32_t);

  NETbcast(&msg, false);
  return true;
}

// ////////////////////////////////////////////////////////////////////////////
bool recvRequestDroid(NETMSG* pMsg)
{
  DROID* pDroid;
  uint32_t droidid, dpid;

  NetGet(pMsg, 0, droidid);									// get the droid's id
  NetGet(pMsg, 4, dpid);									// get the player who needs it.

  if (!(IdToDroid(droidid, ANYPLAYER, &pDroid)))		// find the droid
    return true;										// can't find it, so ignore.

  if (myResponsibility(pDroid->player))					// if resposible
    sendWholeDroid(pDroid, dpid);						// send the whole of the droid

  return true;
}
