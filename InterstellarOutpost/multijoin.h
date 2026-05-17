#pragma once

#include <vector>
#include "DroidDef.h"
#include "NetPlayStub.h"

BOOL sendVersionCheck();
BOOL recvVersionCheck(const NETMSG* pMsg);
BOOL intDisplayMultiJoiningStatus(uint8_t joinCount);
BOOL MultiPlayerLeave(DPID dp);						// A player has left the game.
BOOL MultiPlayerJoin(DPID dp);						// A Player has joined the game.
void setupNewPlayer(DPID dpid, UDWORD player);		// stuff to do when player joins.
void clearPlayer(UDWORD player, BOOL quietly, BOOL removeOil);// wipe a player off the face of the earth.

extern std::vector<DROID*> tempDroidList;
