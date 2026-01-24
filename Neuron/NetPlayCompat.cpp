/*
 * NetPlayCompat.cpp
 *
 * Compatibility layer mapping old DirectPlay NET* API to new NetSystem.
 * This allows gradual migration without breaking existing game code.
 */
#include "pch.h"
#include "NetSystem.h"
#include "NetPlayStub.h"
#include <ctime>

// ////////////////////////////////////////////////////////////////////////
// Globals for compatibility with old code
NETPLAY_GUID GAME_GUID;
NETPLAY NetPlay;
LPNETPLAY lpNetPlay = &NetPlay;

// DirectPlay pointers (set to nullptr - not used with NetSystem)
void* glpDP = nullptr;
void* glpDPL3 = nullptr;
void* glpDPL = nullptr;

// ////////////////////////////////////////////////////////////////////////
// Stats tracking
static struct {
    UDWORD bytesRecvd;
    UDWORD bytesSent;
    UDWORD packetsSent;
    UDWORD packetsRecvd;
} nStats;

// ////////////////////////////////////////////////////////////////////////
// Player callback bridge
static void PlayerCallbackBridge(NetPlayerID player, BOOL joined)
{
    if (joined)
    {
        const NetPlayer* p = NetSystem::GetPlayer(player);
        if (p && player < MaxNumberOfPlayers)
        {
            NetPlay.players[player].dpid = player;
            strncpy(NetPlay.players[player].name, p->name, StringSize - 1);
            NetPlay.players[player].bHost = p->isHost;
            NetPlay.players[player].bSpectator = FALSE;
        }
    }
    else
    {
        if (player < MaxNumberOfPlayers)
            memset(&NetPlay.players[player], 0, sizeof(PLAYER));
    }
    NetPlay.playercount = NetSystem::GetPlayerCount();
}

// ////////////////////////////////////////////////////////////////////////
// Initialization
BOOL NETinit(NETPLAY_GUID g, BOOL bFirstCall)
{
    if (bFirstCall)
    {
        DBPRINTF(("NETPLAY: Init called, MORNIN' \n "));
        
        memset(&NetPlay, 0, sizeof(NETPLAY));
        NetPlay.bComms = TRUE;
        NetPlay.bEncryptAllPackets = FALSE;
        NETsetKey(0x2fe8f810, 0xb72a5, 0x114d0, 0x2a7);
        
        GAME_GUID = g;
        NETuseNetwork(TRUE);
        NETstartLogging();
    }
    
    if (!NetSystem::Initialize())
    {
        DBPRINTF(("NETPLAY: Failed to initialize NetSystem\n"));
        return FALSE;
    }
    
    NetSystem::SetPlayerCallback(PlayerCallbackBridge);
    NetSystem::EnableLogging(TRUE);
    
    DBPRINTF(("NETPLAY: init success\n "));
    return TRUE;
}

HRESULT NETshutdown(void)
{
    NetSystem::Shutdown();
    NETstopLogging();
    DBPRINTF(("NETPLAY: shutdown success\n"));
    return 0;  // DP_OK equivalent
}

HRESULT NETclose(void)
{
    NetSystem::LeaveSession();
    return 0;
}

// ////////////////////////////////////////////////////////////////////////
// Statistics
UDWORD NETgetBytesSent(void)
{
    const NetStats* stats = NetSystem::GetStats();
    return stats ? stats->bytesSent : 0;
}

UDWORD NETgetBytesRecvd(void)
{
    const NetStats* stats = NetSystem::GetStats();
    return stats ? stats->bytesReceived : 0;
}

UDWORD NETgetPacketsSent(void)
{
    const NetStats* stats = NetSystem::GetStats();
    return stats ? stats->packetsSent : 0;
}

UDWORD NETgetPacketsRecvd(void)
{
    const NetStats* stats = NetSystem::GetStats();
    return stats ? stats->packetsReceived : 0;
}

UDWORD NETgetRecentBytesSent(void) { return NETgetBytesSent(); }
UDWORD NETgetRecentPacketsSent(void) { return NETgetPacketsSent(); }
UDWORD NETgetRecentBytesRecvd(void) { return NETgetBytesRecvd(); }

// ////////////////////////////////////////////////////////////////////////
// Send/Receive
BOOL NETsend(NETMSG* msg, DPID player, BOOL guarantee)
{
    NETlogEntry("send", msg->type, msg->size);
    
    if (!NetPlay.bComms)
        return TRUE;
    
    if (msg->size > MaxMsgSize)
    {
        DBERROR(("NETPLAY: Message too large passed to NETsend"));
        return FALSE;
    }
    
    if (NetPlay.bEncryptAllPackets && msg->type != AUDIOMSG)
        NETmanglePacket(msg);
    
    UDWORD totalSize = msg->size + sizeof(msg->size) + sizeof(msg->type) + sizeof(msg->paddedBytes);
    return NetSystem::Send(player, msg, totalSize, guarantee);
}

BOOL NETbcast(NETMSG* msg, BOOL guarantee)
{
    NETlogEntry("bcst", msg->type, msg->size);
    
    if (!NetPlay.bComms)
        return TRUE;
    
    if (msg->size > MaxMsgSize)
    {
        DBERROR(("NETPLAY: Message too large passed to NETbcast"));
        return FALSE;
    }
    
    if (NetPlay.bEncryptAllPackets && msg->type != AUDIOMSG)
        NETmanglePacket(msg);
    
    UDWORD totalSize = msg->size + sizeof(msg->size) + sizeof(msg->type) + sizeof(msg->paddedBytes);
    return NetSystem::Broadcast(msg, totalSize, guarantee);
}

BOOL NETrecv(NETMSG* pMsg)
{
    if (!NetPlay.bComms)
        return FALSE;
    
    NetPlayerID sender;
    UDWORD size = sizeof(NETMSG);
    
    if (!NetSystem::Receive(&sender, pMsg, &size))
        return FALSE;
    
    if (pMsg->type >= ENCRYPTFLAG && pMsg->type != AUDIOMSG)
        NETunmanglePacket(pMsg);
    
    NETlogEntry("recv", pMsg->type, pMsg->size);
    return TRUE;
}

// ////////////////////////////////////////////////////////////////////////
// Protocol (simplified - just initializes networking)
BOOL NETselectProtocol(LPVOID lpConnection)
{
    // With NetSystem, we don't need protocol selection
    // Just return success if we're initialized
    if (NetSystem::IsInitialized())
    {
        DBPRINTF(("NETPLAY: Protocol initialised\n"));
        return TRUE;
    }
    return FALSE;
}

BOOL NETfindProtocol(BOOL Lob)
{
    // Populate with a single "UDP/IP" protocol
    memset(NetPlay.protocols, 0, sizeof(NetPlay.protocols));
    strcpy(NetPlay.protocols[0].name, "UDP/IP (WinSock2)");
    return TRUE;
}

// ////////////////////////////////////////////////////////////////////////
// Game Finding
BOOL NETfindGame(BOOL asynchronously)
{
    memset(NetPlay.games, 0, sizeof(NetPlay.games));
    return NetSystem::StartDiscovery();
}

DWORD NETgetGameFlagsUnjoined(UDWORD gameid, UDWORD flag)
{
    const NetSession* session = NetSystem::GetDiscoveredGame(gameid);
    if (session && flag < 4)
        return session->flags[flag];
    return 0;
}

// ////////////////////////////////////////////////////////////////////////
// Game Hosting/Joining
BOOL NEThostGame(char* SessionName, char* PlayerName, 
                 DWORD one, DWORD two, DWORD three, DWORD four, UDWORD plyrs)
{
    if (!NetSystem::HostSession(SessionName, PlayerName, plyrs))
        return FALSE;
    
    NetSystem::SetSessionFlag(0, one);
    NetSystem::SetSessionFlag(1, two);
    NetSystem::SetSessionFlag(2, three);
    NetSystem::SetSessionFlag(3, four);
    
    NetPlay.bHost = TRUE;
    NetPlay.dpidPlayer = NetSystem::GetLocalPlayerID();
    
    // Copy player info
    const NetPlayer* local = NetSystem::GetPlayer(NetPlay.dpidPlayer);
    if (local)
    {
        strncpy(NetPlay.players[0].name, local->name, StringSize - 1);
        NetPlay.players[0].dpid = NetPlay.dpidPlayer;
        NetPlay.players[0].bHost = TRUE;
    }
    
    NetPlay.playercount = 1;
    
    DBPRINTF(("NETPLAY: hosting game '%s'\n", SessionName));
    return TRUE;
}

BOOL NETjoinGame(NETPLAY_GUID guidSessionInstance, char* playername)
{
    // Find the session with matching GUID (stored in first discovered game for now)
    // In reality, we'd search through discovered games
    const NetSession* session = NetSystem::GetDiscoveredGame(0);
    if (!session)
        return FALSE;
    
    if (!NetSystem::JoinSession(session, playername))
        return FALSE;
    
    NetPlay.bHost = FALSE;
    NetPlay.dpidPlayer = NetSystem::GetLocalPlayerID();
    NetPlay.playercount = NetSystem::GetPlayerCount();
    
    DBPRINTF(("NETPLAY: joined game as '%s'\n", playername));
    return TRUE;
}

BOOL NEThaltJoining(void)
{
    NetSystem::SetSessionOpen(FALSE);
    return TRUE;
}

BOOL NETsetGameFlags(UDWORD flag, DWORD value)
{
    if (flag < 4)
    {
        NetSystem::SetSessionFlag(flag, value);
        return TRUE;
    }
    return FALSE;
}

// ////////////////////////////////////////////////////////////////////////
// Player Functions (from NetUsers.cpp - included here for simplicity)
BOOL NETuseNetwork(BOOL val)
{
    NetPlay.bComms = val;
    return TRUE;
}

UDWORD NETplayerInfo(NETPLAY_GUID* guidinstance)
{
    return NetSystem::GetPlayerCount();
}

BOOL NETchangePlayerName(UDWORD dpid, char* newName)
{
    if (dpid == NetPlay.dpidPlayer)
        return NetSystem::SetPlayerName(newName);
    return FALSE;
}

// ////////////////////////////////////////////////////////////////////////
// Player Data (simplified - stores locally only)
static void* pSingleUserData = nullptr;
static DWORD userDataSize = 0;

BOOL NETgetLocalPlayerData(DPID dpid, void* pData, DWORD* pSize)
{
    if (!NetPlay.bComms || pSingleUserData == nullptr)
        return FALSE;
    
    if (*pSize >= userDataSize)
    {
        memcpy(pData, pSingleUserData, userDataSize);
        *pSize = userDataSize;
        return TRUE;
    }
    return FALSE;
}

BOOL NETgetGlobalPlayerData(DPID dpid, void* pData, DWORD* pSize)
{
    return NETgetLocalPlayerData(dpid, pData, pSize);
}

BOOL NETsetLocalPlayerData(DPID dpid, void* pData, DWORD size)
{
    if (userDataSize == 0 && size > 0)
    {
        pSingleUserData = MALLOC(size);
        userDataSize = size;
    }
    if (pSingleUserData && size <= userDataSize)
    {
        memcpy(pSingleUserData, pData, size);
        return TRUE;
    }
    return FALSE;
}

BOOL NETsetGlobalPlayerData(DPID dpid, void* pData, DWORD size)
{
    return NETsetLocalPlayerData(dpid, pData, size);
}

// ////////////////////////////////////////////////////////////////////////
// Connection setup stubs (previously in NetProv.cpp)
// These are no longer needed with WinSock2 - just return success

BOOL NETsetupTCPIP(void** lpCon, const char* ipAddress)
{
    // With NetSystem, TCP/IP is always available
    // The IP address is used when joining, not during setup
    return TRUE;
}

BOOL NETsetupModem(void** lpCon, char* modemName, UDWORD lineNumber)
{
    // Modem connections not supported in modern implementation
    DBPRINTF(("NETsetupModem: Modem connections are deprecated\n"));
    return FALSE;
}

BOOL NETsetupSerial(void** lpCon, DWORD baud, DWORD stopBits, DWORD parity, DWORD flow, DWORD port)
{
    // Serial connections not supported in modern implementation
    DBPRINTF(("NETsetupSerial: Serial connections are deprecated\n"));
    return FALSE;
}

// ////////////////////////////////////////////////////////////////////////
// Update function - call from game loop
void NETupdate(void)
{
    NetSystem::Update();
}

// ////////////////////////////////////////////////////////////////////////
// Logging functions
static BOOL g_loggingEnabled = FALSE;

BOOL NETstartLogging(void)
{
    g_loggingEnabled = TRUE;
    NetSystem::EnableLogging(TRUE);
    return TRUE;
}

BOOL NETstopLogging(void)
{
    g_loggingEnabled = FALSE;
    NetSystem::EnableLogging(FALSE);
    return TRUE;
}

BOOL NETlogEntry(const char* str, UDWORD a, UDWORD b)
{
    if (g_loggingEnabled)
    {
        DBPRINTF(("NET: %s %u %u\n", str, a, b));
    }
    return TRUE;
}

// ////////////////////////////////////////////////////////////////////////
// Encryption functions
// Simple XOR-based encryption for compatibility

BOOL NETsetKey(UDWORD c1, UDWORD c2, UDWORD c3, UDWORD c4)
{
    NetPlay.cryptKey[0] = c1;
    NetPlay.cryptKey[1] = c2;
    NetPlay.cryptKey[2] = c3;
    NetPlay.cryptKey[3] = c4;
    NetSystem::SetEncryptionKey(c1, c2, c3, c4);
    return TRUE;
}

NETMSG* NETmanglePacket(NETMSG* msg)
{
    if (!NetPlay.bEncryptAllPackets || msg->type == AUDIOMSG)
        return msg;
    
    // Mark as encrypted
    msg->type = static_cast<unsigned char>(msg->type + ENCRYPTFLAG);
    
    // Simple XOR encryption of body
    UDWORD* data = reinterpret_cast<UDWORD*>(msg->body);
    UDWORD words = msg->size / sizeof(UDWORD);
    for (UDWORD i = 0; i < words; i++)
    {
        data[i] ^= NetPlay.cryptKey[i % 4];
    }
    
    return msg;
}

void NETunmanglePacket(NETMSG* msg)
{
    if (msg->type < ENCRYPTFLAG)
        return;
    
    // Unmark encryption
    msg->type = static_cast<unsigned char>(msg->type - ENCRYPTFLAG);
    
    // Simple XOR decryption of body
    UDWORD* data = reinterpret_cast<UDWORD*>(msg->body);
    UDWORD words = msg->size / sizeof(UDWORD);
    for (UDWORD i = 0; i < words; i++)
    {
        data[i] ^= NetPlay.cryptKey[i % 4];
    }
}

BOOL NETmangleData(long* input, long* result, UDWORD dataSize)
{
    UDWORD words = dataSize / sizeof(long);
    for (UDWORD i = 0; i < words; i++)
    {
        result[i] = input[i] ^ static_cast<long>(NetPlay.cryptKey[i % 4]);
    }
    return TRUE;
}

BOOL NETunmangleData(long* input, long* result, UDWORD dataSize)
{
    // XOR is symmetric
    return NETmangleData(input, result, dataSize);
}
