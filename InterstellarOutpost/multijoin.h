#pragma once

#include "DroidDef.h"
#include "NetPlayStub.h"

extern BOOL sendVersionCheck();
extern BOOL recvVersionCheck(const NETMSG* pMsg);
extern BOOL intDisplayMultiJoiningStatus(uint8_t joinCount);
extern BOOL MultiPlayerLeave(DPID dp);						// A player has left the game.
extern BOOL MultiPlayerJoin(DPID dp);						// A Player has joined the game.
extern void setupNewPlayer(DPID dpid, UDWORD player);		// stuff to do when player joins.
extern void clearPlayer(UDWORD player, BOOL quietly, BOOL removeOil);// wipe a player off the face of the earth.

typedef struct DROIDSTORE
{
  DROID* psDroid;
  void* psNext;
} *LPDROIDSTORE;

extern DROIDSTORE* tempDroidList;
