/*
 * NetPlayStub.h
 *
 * Stub replacement for the legacy DirectPlay-based networking system.
 * DirectPlay has been deprecated since Windows 8 and removed from modern SDKs.
 *
 * This header provides empty/disabled implementations to allow the game
 * to compile without networking support. A modern networking solution
 * (e.g., ENet, Steam Networking, or custom UDP) should replace this.
 */
#pragma once

#include <cstdint>
#include <cstring>

// Use project types if available, otherwise define locally
#ifndef BOOL
#define BOOL int
#endif
#ifndef TRUE
#define TRUE 1
#endif
#ifndef FALSE
#define FALSE 0
#endif

using UDWORD = unsigned int;
using UWORD = unsigned short;
using UCHAR = unsigned char;
using DWORD = unsigned long;
using HRESULT = long;

// Stub for GUID (no longer using DirectPlay GUID)
struct NETPLAY_GUID
{
    unsigned long  Data1;
    unsigned short Data2;
    unsigned short Data3;
    unsigned char  Data4[8];
};

// Stub for DPID (DirectPlay Player ID)
#ifndef _DPLOBBY_H_
using DPID = DWORD;
#endif

// ========================================================================
// DirectPlay stub constants (deprecated - networking disabled)
// Guard against inclusion of real DirectPlay headers
// ========================================================================

#ifndef _DPLAY_H_

// DirectPlay Service Provider GUIDs (stubbed - all zeroes)
static const NETPLAY_GUID DPSPGUID_MODEM = {};
static const NETPLAY_GUID DPSPGUID_TCPIP = {};
static const NETPLAY_GUID DPSPGUID_IPX = {};
static const NETPLAY_GUID DPSPGUID_SERIAL = {};

// DirectPlay session flags (stubbed)
#ifndef DPSESSION_JOINDISABLED
#define DPSESSION_JOINDISABLED      0x00000020
#endif

// DirectPlay system message types (stubbed)
#ifndef DPSYS_CREATEPLAYERORGROUP
#define DPSYS_CREATEPLAYERORGROUP   0x0003
#endif
#ifndef DPSYS_DESTROYPLAYERORGROUP
#define DPSYS_DESTROYPLAYERORGROUP  0x0005
#endif
#ifndef DPSYS_HOST
#define DPSYS_HOST                  0x0101
#endif

// DirectPlay player types (stubbed)
#ifndef DPPLAYERTYPE_PLAYER
#define DPPLAYERTYPE_PLAYER         0x00010000
#endif

// DirectPlay serial/modem constants (stubbed)
#ifndef DPCPA_NOFLOW
#define DPCPA_NOFLOW    0
#define DPCPA_XONXOFFFLOW 1
#define DPCPA_RTSFLOW   2
#define DPCPA_DTRFLOW   3
#endif

// Stub message structures for DirectPlay system messages
struct DPMSG_GENERIC { DWORD dwType; };
using LPDPMSG_GENERIC = DPMSG_GENERIC*;

struct DPMSG_DESTROYPLAYERORGROUP { DWORD dwType; DWORD dwPlayerType; DPID dpId; };
using LPDPMSG_DESTROYPLAYERORGROUP = DPMSG_DESTROYPLAYERORGROUP*;

struct DPMSG_CREATEPLAYERORGROUP { DWORD dwType; DWORD dwPlayerType; DPID dpId; };
using LPDPMSG_CREATEPLAYERORGROUP = DPMSG_CREATEPLAYERORGROUP*;

#endif // _DPLAY_H_

// Stub GUID comparison (always returns false - no protocols available)
inline bool IsEqualGUID(const NETPLAY_GUID& a, const NETPLAY_GUID& b)
{
    return memcmp(&a, &b, sizeof(NETPLAY_GUID)) == 0;
}

// Constants
#define MaxNumberOfPlayers  8                   // max number of players in a game.
#define MaxMsgSize          8000                // max size of a message in bytes.
#define StringSize          64                  // size of strings used.
#define ConnectionSize      255                 // max size of a connection description.
#define MaxProtocols        12                  // max number of returnable protocols.
#define MaxGames            12                  // max number of concurrently playable games to allow.

// Stubbed session description (replaces DPSESSIONDESC2)
struct NETPLAY_SESSIONDESC
{
    DWORD dwSize;
    DWORD dwFlags;
    NETPLAY_GUID guidInstance;
    NETPLAY_GUID guidApplication;
    DWORD dwMaxPlayers;
    DWORD dwCurrentPlayers;
    char szSessionName[StringSize];
    char szPassword[StringSize];
    DWORD dwUser1;
    DWORD dwUser2;
    DWORD dwUser3;
    DWORD dwUser4;
};

// Games Storage Structures (stubbed)
struct GAMESTRUCT
{
    char name[StringSize];
    NETPLAY_SESSIONDESC desc;  // Stubbed session description
};

// Protocol storage (stubbed)
struct PROTO
{
    char name[StringSize];
    NETPLAY_GUID guid;
    DWORD size;
    char connection[ConnectionSize];
};

// Message information
struct NETMSG
{
    unsigned short size;
    unsigned char paddedBytes;
    unsigned char type;
    char body[MaxMsgSize];
};
using LPNETMSG = NETMSG*;

#define ENCRYPTFLAG     100     // added to type to determine packet is encrypted.
#define AUDIOMSG        255     // an audio packet (special message)

// Player information
struct PLAYER
{
    DPID dpid;
    char name[StringSize];
    BOOL bHost;
    BOOL bSpectator;
};

// Main netplay structure (stubbed - no DirectPlay pointers)
struct NETPLAY
{
    PROTO protocols[MaxProtocols];
    GAMESTRUCT games[MaxGames];
    PLAYER players[MaxNumberOfPlayers];
    UDWORD playercount;

    // DirectPlay pointers removed - these were:
    // LPDIRECTPLAY4A lpDirectPlay4A;
    // HANDLE hPlayerEvent;
    // DPID dpidPlayer;
    void* lpDirectPlay4A;   // Stub - always nullptr
    void* hPlayerEvent;     // Stub - always nullptr
    DPID dpidPlayer;

    BOOL bComms;            // actually do the comms?
    BOOL bHost;             // TRUE if we are hosting the session
    BOOL bLobbyLaunched;    // true if app launched by a lobby
    BOOL bSpectator;        // true if just spectating

    BOOL bEncryptAllPackets;
    UDWORD cryptKey[4];

    BOOL bCaptureInUse;
    BOOL bAllowCaptureRecord;
    BOOL bAllowCapturePlay;
};
using LPNETPLAY = NETPLAY*;

// Global variables (defined in NetPlayStub.cpp)
extern NETPLAY NetPlay;
extern LPNETPLAY lpNetPlay;
extern NETPLAY_GUID GAME_GUID;

// Stub pointers (always nullptr)
extern void* glpDP;
extern void* glpDPL3;
extern void* glpDPL;

// ========================================================================
// Function declarations - implementations in NetPlayCompat.cpp (UDP networking)
// ========================================================================

// Connection setup functions
extern BOOL NETsetupModem(void** addr, char* Phoneno, UDWORD modemToUse);
extern BOOL NETsetupTCPIP(void** addr, const char* machine);
extern BOOL NETsetupSerial(void** addr, DWORD ComPort, DWORD BaudRate, DWORD StopBits, DWORD Parity, DWORD FlowControl);

// IPX setup - inline stub (deprecated, not implemented in NetPlayCompat)
inline BOOL NETsetupIPX(void** addr)
{
    (void)addr;
    return FALSE;
}

// Initialization
extern BOOL NETinit(NETPLAY_GUID g, BOOL bFirstCall);
extern BOOL NETfindProtocol(BOOL Lob);
extern BOOL NETselectProtocol(void* lpConnection);

// Send/Receive
extern BOOL NETsend(NETMSG* msg, DPID player, BOOL guarantee);
extern BOOL NETbcast(NETMSG* msg, BOOL guarantee);
extern BOOL NETrecv(NETMSG* msg);

// Session management
extern HRESULT NETclose(void);
extern HRESULT NETshutdown(void);

// Statistics
extern UDWORD NETgetBytesSent(void);
extern UDWORD NETgetPacketsSent(void);
extern UDWORD NETgetBytesRecvd(void);
extern UDWORD NETgetPacketsRecvd(void);
extern UDWORD NETgetRecentBytesSent(void);
extern UDWORD NETgetRecentPacketsSent(void);
extern UDWORD NETgetRecentBytesRecvd(void);

// Game flags
extern DWORD NETgetGameFlagsUnjoined(UDWORD gameid, UDWORD flag);
extern BOOL NETsetGameFlags(UDWORD flag, DWORD value);
extern BOOL NEThaltJoining(void);
extern BOOL NETfindGame(BOOL asynchronously);
extern BOOL NETjoinGame(NETPLAY_GUID guidSessionInstance, char* playername);
extern BOOL NEThostGame(char* SessionName, char* PlayerName, DWORD one, DWORD two, DWORD three, DWORD four, UDWORD plyrs);

// Network users
extern BOOL NETuseNetwork(BOOL val);
extern UDWORD NETplayerInfo(NETPLAY_GUID* guidinstance);
extern BOOL NETchangePlayerName(UDWORD dpid, char* newName);
extern BOOL NETgetLocalPlayerData(DPID dpid, void* pData, DWORD* pSize);
extern BOOL NETgetGlobalPlayerData(DPID dpid, void* pData, DWORD* pSize);
extern BOOL NETsetLocalPlayerData(DPID dpid, void* pData, DWORD size);
extern BOOL NETsetGlobalPlayerData(DPID dpid, void* pData, DWORD size);

// Logging
extern BOOL NETlogEntry(const char* str, UDWORD a, UDWORD b);
extern BOOL NETstopLogging(void);
extern BOOL NETstartLogging(void);

// Audio capture/playback stubs (not implemented in UDP version)
inline BOOL NETprocessAudioCapture(void) { return FALSE; }
inline BOOL NETstopAudioCapture(void) { return FALSE; }
inline BOOL NETstartAudioCapture(void) { return FALSE; }
inline BOOL NETshutdownAudioCapture(void) { return FALSE; }
inline BOOL NETinitAudioCapture(void) { return FALSE; }
inline BOOL NETinitPlaybackBuffer(void* pDs) { (void)pDs; return FALSE; }
inline void NETplayIncomingAudio(NETMSG* pMsg) { (void)pMsg; }
inline BOOL NETqueueIncomingAudio(unsigned char* lpbSoundData, DWORD dwSoundBytes, BOOL bStream)
{
    (void)lpbSoundData; (void)dwSoundBytes; (void)bStream;
    return FALSE;
}
inline BOOL NETshutdownAudioPlayback(void) { return FALSE; }

// Encryption - declared extern, implemented in NetPlayCompat.cpp
extern BOOL NETsetKey(UDWORD c1, UDWORD c2, UDWORD c3, UDWORD c4);
extern NETMSG* NETmanglePacket(NETMSG* msg);
extern void NETunmanglePacket(NETMSG* msg);
extern BOOL NETmangleData(long* input, long* result, UDWORD dataSize);
extern BOOL NETunmangleData(long* input, long* result, UDWORD dataSize);

// Hash functions (keep functional)
UDWORD NEThashFile(char* pFileName);
UCHAR NEThashVal(UDWORD value);
UDWORD NEThashBuffer(const uint8_t* pData, UDWORD size);

// System message handler - provided by game code (Multiplay.cpp)
// This callback is called by the networking layer to handle DirectPlay system messages
// With networking disabled, this is never called but the game still provides an implementation
extern BOOL DirectPlaySystemMessageHandler(void* msg);

// Macros for message building (unchanged)
#define NetAddByte(m, pos, thing) \
    memcpy(&(m.body[pos]), &(thing), sizeof(uint8_t))

#define NetAdd(m,pos,thing) \
    memcpy(&(m.body[pos]),&(thing),sizeof(thing))

#define NetAdd2(m,pos,thing) \
    memcpy( &((*m).body[pos]), &(thing), sizeof(thing))

#define NetGet(m,pos,thing) \
    memcpy(&(thing),&(m->body[pos]),sizeof(thing))

#define NetAddSt(m,pos,stri) \
    strcpy(&(m.body[pos]),stri)
