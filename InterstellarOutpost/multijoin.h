#pragma once

#include "DroidDef.h"
#include "netplay.h"

extern BOOL sendVersionCheck();
extern BOOL recvVersionCheck(const NETMSG* pMsg);
extern BOOL intDisplayMultiJoiningStatus(UBYTE joinCount);
extern BOOL MultiPlayerLeave(DPID dp);						// A player has left the game.
extern BOOL MultiPlayerJoin(DPID dp);						// A Player has joined the game.
extern VOID setupNewPlayer(DPID dpid, UDWORD player);		// stuff to do when player joins.
extern VOID clearPlayer(UDWORD player, BOOL quietly, BOOL removeOil);// wipe a player off the face of the earth.

typedef struct DROIDSTORE
{
  DROID* psDroid;
  VOID* psNext;
} DROIDSTORE, *LPDROIDSTORE;

extern DROIDSTORE* tempDroidList;
