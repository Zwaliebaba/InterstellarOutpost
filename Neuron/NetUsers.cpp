#include "pch.h"
#include "netplay.h"

BOOL NETuseNetwork(BOOL val);
BOOL FAR PASCAL Playercounter(DPID dpId, DWORD dwPlayerType, LPCDPNAME lpName, DWORD dwFlags, LPVOID lpContext);
UDWORD NETplayerInfo(LPGUID guidinstance);
BOOL NETchangePlayerName(UDWORD dpid, char* newName);
BOOL NETgetLocalPlayerData(DPID dpid,void* pData, DWORD* pSize);
BOOL NETgetGlobalPlayerData(DPID dpid,void* pData, DWORD* pSize);
BOOL NETsetLocalPlayerData(DPID dpid,void* pData, DWORD size);
BOOL NETsetGlobalPlayerData(DPID dpid,void* pData, DWORD size);

void* pSingleUserData;		// single player mode. a local copy...
DWORD userDataSize = 0;

// call to disable/enable ALL comms. Absolute arse of a thing, be very careful!
BOOL NETuseNetwork(BOOL val)
{
  if (val)
    NetPlay.bComms = TRUE;
  else
    NetPlay.bComms = FALSE;
  return TRUE;
}

// ////////////////////////////////////////////////////////////////////////
BOOL NETgetLocalPlayerData(DPID dpid,void* pData, DWORD* pSize)
{
  HRESULT hr;

  if (!NetPlay.bComms)
  {
    memcpy(pData, pSingleUserData, userDataSize);
    return TRUE;
  }

  hr = IDirectPlayX_GetPlayerData(glpDP, dpid, pData, pSize, DPGET_LOCAL);
  if (hr == DP_OK)
    return TRUE;
  DBPRINTF(("NETPLAY: failed to get Local Player Data\n"));
  return FALSE;
}

// ////////////////////////////////////////////////////////////////////////
BOOL NETgetGlobalPlayerData(DPID dpid,void* pData, DWORD* pSize)
{
  HRESULT hr;

  if (!NetPlay.bComms)
  {
    memcpy(pData, pSingleUserData, userDataSize);
    return TRUE;
  }

  hr = IDirectPlayX_GetPlayerData(glpDP, dpid, pData, pSize, DPGET_REMOTE);

  IDirectPlayX_SetPlayerData(glpDP, dpid, pData, *pSize, DPSET_LOCAL);	// update local copy 

  if (hr == DP_OK)
    return TRUE;
  DBPRINTF(("NETPLAY: failed to get Global Player Data\n"));
  return FALSE;
}

// ////////////////////////////////////////////////////////////////////////
BOOL NETsetLocalPlayerData(DPID dpid,void* pData, DWORD size)
{
  HRESULT hr;

  if (!NetPlay.bComms)
  {
    if (userDataSize == 0)
    {
      pSingleUserData = MALLOC(size);
      userDataSize = size;
    }
    memcpy(pSingleUserData, pData, userDataSize);
    return TRUE;
  }

  hr = IDirectPlayX_SetPlayerData(glpDP, dpid, pData, size, DPSET_LOCAL);
  if (hr == DP_OK)
    return TRUE;
  DBPRINTF(("NETPLAY: failed to set Local Player Data\n"));
  return FALSE;
}

// ////////////////////////////////////////////////////////////////////////
BOOL NETsetGlobalPlayerData(DPID dpid,void* pData, DWORD size)
{
  HRESULT hr;

  if (!NetPlay.bComms)
  {
    if (userDataSize == 0)
    {
      pSingleUserData = MALLOC(size);
      userDataSize = size;
    }
    memcpy(pSingleUserData, pData, userDataSize);
    return TRUE;
  }

  hr = IDirectPlayX_SetPlayerData(glpDP, dpid, pData, size, DPSET_GUARANTEED | DPSET_REMOTE);
  if (hr == DP_OK)
    return TRUE;
  DBPRINTF(("NETPLAY: failed to set Global Player Data\n"));
  return FALSE;
}

// ////////////////////////////////////////////////////////////////////////
// ////////////////////////////////////////////////////////////////////////
// functions to examine players in a given game.
BOOL FAR PASCAL Playercounter(DPID dpId, DWORD dwPlayerType, LPCDPNAME lpName, DWORD dwFlags, LPVOID lpContext)
{
  if (NetPlay.playercount == MaxNumberOfPlayers)
  {
    DBPRINTF(("NETPLAY: max players reached, ignoring others\n"));
    return FALSE;
  }

  // dont add spectators!
  if (dwFlags & DPENUMPLAYERS_SPECTATOR)
    return TRUE;

  //record name
  strcpy(NetPlay.players[NetPlay.playercount].name, (char*)(lpName->lpszShortName));

  // record dpid
  NetPlay.players[NetPlay.playercount].dpid = dpId;

  // record player type
  if (dwFlags & DPENUMPLAYERS_SERVERPLAYER)
    NetPlay.players[NetPlay.playercount].bHost = TRUE;
  else
    NetPlay.players[NetPlay.playercount].bHost = FALSE;

  if (dwFlags & DPENUMPLAYERS_SPECTATOR)
    NetPlay.players[NetPlay.playercount].bSpectator = TRUE;
  else
    NetPlay.players[NetPlay.playercount].bSpectator = FALSE;

  NetPlay.playercount++;

  return (TRUE);
}

// ////////////////////////////////////////////////////////////////////////
// count players. call with null to enumerate the game already joined.
UDWORD NETplayerInfo(LPGUID guidinstance)
{
  NetPlay.playercount = 0;													// reset player counter

  if (!NetPlay.bComms)
  {
    NetPlay.playercount = 1;
    NetPlay.players[0].bHost = TRUE;
    NetPlay.players[0].bSpectator = FALSE;
    NetPlay.players[0].dpid = 1;
    return 1;
  }

  ZeroMemory(NetPlay.players, (sizeof(PLAYER)*MaxNumberOfPlayers));	// reset player info

  if ((NetPlay.bHost == TRUE) || (guidinstance == nullptr))
    IDirectPlayX_EnumPlayers(glpDP, NULL, Playercounter, NULL, 0); //DPENUMPLAYERS_REMOTE);   		
  else
    IDirectPlayX_EnumPlayers(glpDP, guidinstance, Playercounter, NULL, DPENUMPLAYERS_SESSION);

  return NetPlay.playercount;
}

// ////////////////////////////////////////////////////////////////////////
// rename the local player
//
// dont call this a lot, since it uses a guaranteed msg.
BOOL NETchangePlayerName(UDWORD dpid, char* newName)
{
  HRESULT hr;
  DPNAME name;
  DPID dp = dpid;
  ZeroMemory(&name, sizeof(DPNAME));								// fill out name structure
  name.dwSize = sizeof(DPNAME);
  name.lpszShortNameA = newName;
  name.lpszLongNameA = nullptr;

  if (!NetPlay.bComms)
  {
    strcpy(NetPlay.players[0].name, newName);
    return TRUE;
  }

  hr = IDirectPlayX_SetPlayerName(glpDP, dp, &name, DPSET_REMOTE);

  if (hr != DP_OK)
  {
    DBPRINTF(("NETPLAY: failed to change a players name\n"));
    return FALSE;
  }
  return TRUE;
}

// ////////////////////////////////////////////////////////////////////////
// ////////////////////////////////////////////////////////////////////////
// Functions for spectators.

// ////////////////////////////////////////////////////////////////////////
