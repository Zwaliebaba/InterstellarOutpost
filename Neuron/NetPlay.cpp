#include "pch.h"
#include "netlobby.h"
#include "netplay.h"
#include "netsupp.h"
#include "time.h"

#pragma comment(lib, "Ole32.lib")

// ////////////////////////////////////////////////////////////////////////
// Variables 
GUID GAME_GUID;

LPDIRECTPLAY4 glpDP = nullptr;						// Directplay object pointer.
LPDIRECTPLAYLOBBY3 glpDPL3 = nullptr;						// Lobby pointer
LPDIRECTPLAYLOBBYA glpDPL = nullptr;						// Lobby pointer

NETPLAY NetPlay;

// ////////////////////////////////////////////////////////////////////////
using NETSTATS = struct
{					// data regarding the last one second or so.
  UDWORD bytesRecvd;
  UDWORD bytesSent;		// number of bytes sent in about 1 sec.
  UDWORD packetsSent;
  UDWORD packetsRecvd;
};

static NETSTATS nStats;
static UDWORD protocount = 0;

extern void* pSingleUserData;		// single player mode. a local copy...
extern DWORD userDataSize;

extern void* lpPermDescription;		// description data store.
extern UDWORD descriptionSize;

// ////////////////////////////////////////////////////////////////////////
// Prototypes
BOOL NETinit(GUID g, BOOL bFirstCall);
HRESULT NETshutdown(void);
UDWORD NETgetBytesSent(void);
UDWORD NETgetPacketsSent(void);
UDWORD NETgetBytesRecvd(void);
UDWORD NETgetPacketsRecvd(void);
UDWORD NETgetRecentBytesSent(void);
UDWORD NETgetRecentPacketsSent(void);
UDWORD NETgetRecentBytesRecvd(void);
UDWORD NETgetRecentPacketsRecvd(void);
BOOL NETsend(NETMSG* msg, DPID player, BOOL guarantee);
BOOL NETbcast(NETMSG* msg, BOOL guarantee);
BOOL NETrecv(NETMSG* msg);
BOOL NETselectProtocol(LPVOID lpConnection);
BOOL FAR PASCAL NETfindProtocolCallback(LPCGUID lpguidSP, LPVOID lpConnection, DWORD dwConnectionSize, LPCDPNAME lpName, DWORD dwFlags,
                                        LPVOID lpContext);
BOOL NETfindProtocol(BOOL Lob);

// ////////////////////////////////////////////////////////////////////////
// setup stuff
BOOL NETinit(GUID g, BOOL bFirstCall)
{
  HRESULT hr;
  LPDIRECTPLAYLOBBY glpTEMP;					// for setting overrides.
  UDWORD i;

  CoInitialize(nullptr);

  if (bFirstCall)
  {
    DBPRINTF(("NETPLAY: Init called, MORNIN' \n "));

    NetPlay.bLobbyLaunched = FALSE;				// clean up 
    NetPlay.lpDirectPlay4A = nullptr;
    NetPlay.hPlayerEvent = nullptr;
    NetPlay.dpidPlayer = 0;
    NetPlay.bHost = 0;
    NetPlay.bComms = TRUE;

    NetPlay.bEncryptAllPackets = FALSE;
    NETsetKey(0x2fe8f810, 0xb72a5, 0x114d0, 0x2a7);	// j-random key to get us started

    NetPlay.bAllowCaptureRecord = FALSE;
    NetPlay.bAllowCapturePlay = FALSE;
    NetPlay.bCaptureInUse = FALSE;

    for (i = 0; i < MaxNumberOfPlayers; i++)
    {
      ZeroMemory(&NetPlay.protocols[i], sizeof(PROTO));
      ZeroMemory(&NetPlay.players[i], sizeof(PLAYER));
      ZeroMemory(&NetPlay.games[i], sizeof(GAMESTRUCT));
    }
    GAME_GUID = g;

    NETuseNetwork(TRUE);
    NETstartLogging();
  }

  if (NETconnectToLobby(&NetPlay))			// try to connect to lobby
  // we were lobby launched.	
  // dont need to do anymore, we are connected.
    DBPRINTF(("NETPLAY: LobbyLaunched\n"));
  else
  {	// not lobby launched.
    hr = CreateDirectPlayInterface(&glpDP);	// Create an IDirectPlay4 interface
    if (FAILED(hr))
      return FALSE;

    hr = DirectPlayLobbyCreateA(nullptr, &glpTEMP, nullptr, nullptr, 0);
    hr = IDirectPlayLobby_QueryInterface(glpTEMP, IID_IDirectPlayLobby3, (LPVOID*)&glpDPL3);
  }

  if (FAILED(hr))
    return FALSE;

  DBPRINTF(("NETPLAY: init success\n "));
  return TRUE;
}

void freePermMalloc(void);

// ////////////////////////////////////////////////////////////////////////
// SHUTDOWN THE CONNECTION.
HRESULT NETshutdown(void)
{
  if (NetPlay.dpidPlayer || NetPlay.lpDirectPlay4A)
  {
    IDirectPlay_DestroyPlayer(glpDP, NetPlay.dpidPlayer);
    NetPlay.dpidPlayer = 0;
  }

  if (userDataSize)					// free player data store.
  {
    FREE(pSingleUserData);
    userDataSize = 0;
  }

  if (descriptionSize)					// free connection info malloc area
    freePermMalloc();

  if (glpDPL)
    IDirectPlayLobby_Release(glpDPL);

  if (glpDP)
  {
    IDirectPlayX_Close(glpDP);
    IDirectPlayX_Release(glpDP);
  }

  NETstopLogging();
  DBPRINTF(("NETPLAY: shutdown success\n"));
  return DP_OK;
}

// ////////////////////////////////////////////////////////////////////////
// ////////////////////////////////////////////////////////////////////////
// Send and Recv functions

// ////////////////////////////////////////////////////////////////////////
// return bytes of data sent recently.
UDWORD NETgetBytesSent(void)
{
  static UDWORD lastsec = 0;
  static UDWORD timy = 0;

  if (static_cast<UDWORD>(::clock()) > timy + CLOCKS_PER_SEC)
  {
    timy = ::clock();
    lastsec = nStats.bytesSent;
    nStats.bytesSent = 0;
  }

  return lastsec;
}

UDWORD NETgetRecentBytesSent(void) { return nStats.bytesSent; }

UDWORD NETgetBytesRecvd(void)
{
  static UDWORD lastsec = 0;
  static UDWORD timy = 0;
  if (static_cast<UDWORD>(::clock()) > timy + CLOCKS_PER_SEC)
  {
    timy = ::clock();
    lastsec = nStats.bytesRecvd;
    nStats.bytesRecvd = 0;
  }
  return lastsec;
}

UDWORD NETgetRecentBytesRecvd(void) { return nStats.bytesRecvd; }

//return number of packets sent last sec.
UDWORD NETgetPacketsSent(void)
{
  static UDWORD lastsec = 0;
  static UDWORD timy = 0;

  if (static_cast<UDWORD>(::clock()) > timy + CLOCKS_PER_SEC)
  {
    timy = ::clock();
    lastsec = nStats.packetsSent;
    nStats.packetsSent = 0;
  }

  return lastsec;
}

UDWORD NETgetRecentPacketsSent(void) { return nStats.packetsSent; }

UDWORD NETgetPacketsRecvd(void)
{
  static UDWORD lastsec = 0;
  static UDWORD timy = 0;
  if (static_cast<UDWORD>(::clock()) > timy + CLOCKS_PER_SEC)
  {
    timy = ::clock();
    lastsec = nStats.packetsRecvd;
    nStats.packetsRecvd = 0;
  }
  return lastsec;
}

UDWORD NETgetRecentPacketsRecvd(void) { return nStats.packetsRecvd; }

// ////////////////////////////////////////////////////////////////////////
// Send a message to a player, option to guarantee message
BOOL NETsend(NETMSG* msg, DPID player, BOOL guarantee)
{
  HRESULT hr;

  NETlogEntry("send", msg->type, msg->size);

  if (!NetPlay.bComms)
    return TRUE;

  if (msg->size > MaxMsgSize)
    DBERROR(("NETPLAY: Message too large passed to NETsend"));

  if (NetPlay.bEncryptAllPackets && msg->type != AUDIOMSG)	// optionally encrypt all packets.
    NETmanglePacket(msg);

  // send it.			
  if (guarantee == TRUE)
    hr = IDirectPlayX_Send(glpDP, NetPlay.dpidPlayer, player, DPSEND_GUARANTEED, msg,
                           msg->size + sizeof(msg->size) + sizeof(msg->type)+ sizeof(msg->paddedBytes));
  else
    hr = IDirectPlayX_Send(glpDP, NetPlay.dpidPlayer, player, 0, msg, msg->size + sizeof(msg->size) + sizeof(msg->type)+sizeof(msg->paddedBytes));

  if (hr != DP_OK) //error!
    return FALSE;

  nStats.bytesSent += msg->size + sizeof(msg->size) + sizeof(msg->type) + sizeof(msg->paddedBytes);
  nStats.packetsSent += 1;
  return TRUE;
}

// ////////////////////////////////////////////////////////////////////////
// broadcast a message to all players.
BOOL NETbcast(NETMSG* msg, BOOL guarantee)
{
  HRESULT hr;

  NETlogEntry("bcst", msg->type, msg->size);

  if (!NetPlay.bComms)
    return TRUE;

  if (msg->size > MaxMsgSize)
    DBERROR(("NETPLAY: Message Too large passed to NETbcast"));

  if (NetPlay.bEncryptAllPackets && msg->type != AUDIOMSG)	// optionally encrypt all packets.
    NETmanglePacket(msg);

  // send it.			
  if (guarantee == TRUE)
    hr = IDirectPlayX_Send(glpDP, NetPlay.dpidPlayer, DPID_ALLPLAYERS, DPSEND_GUARANTEED, msg,
                           msg->size + sizeof(msg->size) + sizeof(msg->type) + sizeof(msg->paddedBytes));
  else
    hr = IDirectPlayX_Send(glpDP, NetPlay.dpidPlayer, DPID_ALLPLAYERS, 0, msg,
                           msg->size + sizeof(msg->size)+ sizeof(msg->type) +sizeof(msg->paddedBytes));

  if (hr != DP_OK) //error!
    return FALSE;

  nStats.bytesSent += msg->size + sizeof(msg->size) + sizeof(msg->type) + sizeof(msg->paddedBytes);
  nStats.packetsSent += 1;
  return TRUE;
}

// ////////////////////////////////////////////////////////////////////////
// receive a message over the current connection
BOOL NETrecv(NETMSG* pMsg)
{
  //	NETMSG		mTemp;
  DPID idTo, idFrom;
  HRESULT hr;

  DWORD bufsize = sizeof(NETMSG);		// can only be as big as a NETMSG.

  if (!NetPlay.bComms)
    return FALSE;

  idFrom = 0;
  idTo = 0;
  hr = IDirectPlayX_Receive(glpDP, &idFrom, &idTo, DPRECEIVE_ALL, pMsg, &bufsize);

  if (hr == DPERR_NOMESSAGES)
    return FALSE;									// no more messages waiting.

  if (hr != DP_OK)
  {
    DBPRINTF(("NETPLAY: failed to recv on NETrecv\n"));
    return FALSE;
  }

  nStats.bytesRecvd += bufsize;						// note how much came in.
  nStats.packetsRecvd += 1;

  if (idFrom == DPID_SYSMSG)
  {
    NETlogEntry("SYSM", 0, pMsg->size);

    DirectPlaySystemMessageHandler(pMsg);			//it's a system message. argh!
    return FALSE;									// return false since it could be important not to keep going..
  }

  if (pMsg->type >= ENCRYPTFLAG && pMsg->type != AUDIOMSG)	// decrypt if required..
    NETunmanglePacket(pMsg);
  NETlogEntry("recv", pMsg->type, pMsg->size);

  return TRUE;
}

// ////////////////////////////////////////////////////////////////////////
// ////////////////////////////////////////////////////////////////////////
// Protocol functions

// select a current protocol. Call with a connection returned by findprotocol.
BOOL NETselectProtocol(LPVOID lpConnection)
{
  HRESULT hr;

  hr = IDirectPlayX_InitializeConnection(glpDP, lpConnection, 0);		// initialize the connection
  if (hr == DP_OK)
  {
    DBPRINTF(("NETPLAY: Protocol initialised\n"));
    return TRUE;
  }
  if (hr == DPERR_ALREADYINITIALIZED)
  {
    if (NetPlay.bLobbyLaunched)												// lobby shouldn't disconnect in this way.
    {
      DBPRINTF(("NETPLAY: attempted a reconnect in a lobby, ignoring since already connected.\n"));
      return TRUE;
    }

    DBPRINTF(("NETPLAY: Protocol Already Initialized trying restart\n"));

    NETshutdown();													// try restart
    NETinit(GAME_GUID,FALSE);
    hr = IDirectPlayX_InitializeConnection(glpDP, lpConnection, 0);	// initialize the connection
    if (hr == DP_OK)
    {
      DBPRINTF(("NETPLAY: protocol restart OK\n"));
      return TRUE;
    }
    DBPRINTF(("NETPLAY: failed to restart protocol \n"));
    return FALSE;
  }
  if (hr == DPERR_INVALIDFLAGS)
    DBPRINTF(("NETPLAY: Bad Flags.\n"));
  else if (hr == DPERR_INVALIDPARAMS)
    DBPRINTF(("NETPLAY: Invalid Parameters. for initconnection\n"));

  else if (hr == DPERR_UNAVAILABLE)
    DBPRINTF(("NETPLAY: protocol Unavailable.\n"));
  else
    DBPRINTF(("NETPLAY:Can't select desired protocol. UNKNOWN ERROR\n"));
  // Couldn't init this connection.

  return FALSE;
}

BOOL FAR PASCAL NETfindProtocolCallback(LPCGUID lpguidSP, LPVOID lpConnection, DWORD dwConnectionSize, LPCDPNAME lpName, DWORD dwFlags,
                                        LPVOID lpContext)
{
  if (protocount >= MaxProtocols)
  {
    DBPRINTF(("NETPLAY:Maximum number of protocols exceeded.terminating search\n"));
    return FALSE;
  }

  NetPlay.protocols[protocount].guid = *lpguidSP;
  NetPlay.protocols[protocount].size = dwConnectionSize;

  strcpy(NetPlay.protocols[protocount].name, (char*)lpName->lpszShortName);
  memcpy(&NetPlay.protocols[protocount].connection, lpConnection, dwConnectionSize);
  protocount = protocount + 1;

  return TRUE;
}

// ////////////////////////////////////////////////////////////////////////
// call with true to enumerate available protocols.
BOOL NETfindProtocol(BOOL Lob)
{
  HRESULT hr;

  protocount = 0;
  ZeroMemory(NetPlay.protocols, (MaxProtocols*sizeof(PROTO)));	// clear the proto list.

  if (Lob == TRUE)
    hr = IDirectPlayX_EnumConnections(glpDP, &GAME_GUID, NETfindProtocolCallback, NULL, DPCONNECTION_DIRECTPLAYLOBBY);
  else
    hr = IDirectPlayX_EnumConnections(glpDP, &GAME_GUID, NETfindProtocolCallback, NULL, 0);

  if (hr != DP_OK)
  {
    DBPRINTF(("NETPLAY: Find Protocol failed\n"));
    return FALSE;
  }
  return TRUE;
}

