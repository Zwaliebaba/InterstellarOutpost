#pragma once

#include <vector>
#include "DroidDef.h"
#include "NetPlayStub.h"

bool sendVersionCheck();
bool recvVersionCheck(const NETMSG* pMsg);
bool intDisplayMultiJoiningStatus(uint8_t joinCount);
bool MultiPlayerLeave(DPID dp);						// A player has left the game.
bool MultiPlayerJoin(DPID dp);						// A Player has joined the game.
void setupNewPlayer(DPID dpid, UDWORD player);		// stuff to do when player joins.
void clearPlayer(UDWORD player, bool quietly, bool removeOil);// wipe a player off the face of the earth.

extern std::vector<DROID*> tempDroidList;
