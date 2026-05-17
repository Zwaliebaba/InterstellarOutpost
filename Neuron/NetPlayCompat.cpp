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
#include <memory>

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
    uint32_t bytesRecvd;
    uint32_t bytesSent;
    uint32_t packetsSent;
    uint32_t packetsRecvd;
} nStats;

// ////////////////////////////////////////////////////////////////////////
// Player callback bridge
static void PlayerCallbackBridge(NetPlayerID player, bool joined)
{
    if (joined)
    {
        const NetPlayer* p = NetSystem::GetPlayer(player);
        if (p && player < MaxNumberOfPlayers)
        {
            NetPlay.players[player].dpid = player;
            strncpy(NetPlay.players[player].name, p->name, StringSize - 1);
            NetPlay.players[player].bHost = p->isHost;
            NetPlay.players[player].bSpectator = false;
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
bool NETinit(NETPLAY_GUID g, bool bFirstCall)
{
    if (bFirstCall)
    {
        DebugTrace("NETPLAY: Init called MORNIN' \n ");
        
        memset(&NetPlay, 0, sizeof(NETPLAY));
        NetPlay.bComms = true;
        NetPlay.bEncryptAllPackets = false;
        NETsetKey(0x2fe8f810, 0xb72a5, 0x114d0, 0x2a7);
        
        GAME_GUID = g;
        NETuseNetwork(true);
        NETstartLogging();
    }
    
    if (!NetSystem::Initialize())
    {
        DebugTrace("NETPLAY: Failed to initialize NetSystem\n");
        return false;
    }
    
    NetSystem::SetPlayerCallback(PlayerCallbackBridge);
    NetSystem::EnableLogging(true);
    
    DebugTrace("NETPLAY: init success\n ");
    return true;
}

HRESULT NETshutdown(void)
{
    NetSystem::Shutdown();
    NETstopLogging();
    DebugTrace("NETPLAY: shutdown success\n");
    return 0;  // DP_OK equivalent
}

HRESULT NETclose(void)
{
    NetSystem::LeaveSession();
    return 0;
}

// ////////////////////////////////////////////////////////////////////////
// Statistics
uint32_t NETgetBytesSent(void)
{
    const NetStats* stats = NetSystem::GetStats();
    return stats ? stats->bytesSent : 0;
}

uint32_t NETgetBytesRecvd(void)
{
    const NetStats* stats = NetSystem::GetStats();
    return stats ? stats->bytesReceived : 0;
}

uint32_t NETgetPacketsSent(void)
{
    const NetStats* stats = NetSystem::GetStats();
    return stats ? stats->packetsSent : 0;
}

uint32_t NETgetPacketsRecvd(void)
{
    const NetStats* stats = NetSystem::GetStats();
    return stats ? stats->packetsReceived : 0;
}

uint32_t NETgetRecentBytesSent(void) { return NETgetBytesSent(); }
uint32_t NETgetRecentPacketsSent(void) { return NETgetPacketsSent(); }
uint32_t NETgetRecentBytesRecvd(void) { return NETgetBytesRecvd(); }

// ////////////////////////////////////////////////////////////////////////
// Send/Receive
bool NETsend(NETMSG* msg, DPID player, bool guarantee)
{
    NETlogEntry("send", msg->type, msg->size);
    
    if (!NetPlay.bComms)
        return true;
    
    if (msg->size > MaxMsgSize)
    {
        Fatal("NETPLAY: Message too large passed to NETsend");
        return false;
    }
    
    if (NetPlay.bEncryptAllPackets && msg->type != AUDIOMSG)
        NETmanglePacket(msg);
    
    uint32_t totalSize = msg->size + sizeof(msg->size) + sizeof(msg->type) + sizeof(msg->paddedBytes);
    return NetSystem::Send(player, msg, totalSize, guarantee);
}

bool NETbcast(NETMSG* msg, bool guarantee)
{
    NETlogEntry("bcst", msg->type, msg->size);
    
    if (!NetPlay.bComms)
        return true;
    
    if (msg->size > MaxMsgSize)
    {
        Fatal("NETPLAY: Message too large passed to NETbcast");
        return false;
    }
    
    if (NetPlay.bEncryptAllPackets && msg->type != AUDIOMSG)
        NETmanglePacket(msg);
    
    uint32_t totalSize = msg->size + sizeof(msg->size) + sizeof(msg->type) + sizeof(msg->paddedBytes);
    return NetSystem::Broadcast(msg, totalSize, guarantee);
}

bool NETrecv(NETMSG* pMsg)
{
    if (!NetPlay.bComms)
        return false;
    
    NetPlayerID sender;
    uint32_t size = sizeof(NETMSG);
    
    if (!NetSystem::Receive(&sender, pMsg, &size))
        return false;
    
    if (pMsg->type >= ENCRYPTFLAG && pMsg->type != AUDIOMSG)
        NETunmanglePacket(pMsg);
    
    NETlogEntry("recv", pMsg->type, pMsg->size);
    return true;
}

// ////////////////////////////////////////////////////////////////////////
// Protocol (simplified - just initializes networking)
bool NETselectProtocol(LPVOID lpConnection)
{
    // With NetSystem, we don't need protocol selection
    // Just return success if we're initialized
    if (NetSystem::IsInitialized())
    {
        DebugTrace("NETPLAY: Protocol initialised\n");
        return true;
    }
    return false;
}

bool NETfindProtocol(bool Lob)
{
    // Populate with a single "UDP/IP" protocol
    memset(NetPlay.protocols, 0, sizeof(NetPlay.protocols));
    strcpy(NetPlay.protocols[0].name, "UDP/IP (WinSock2)");
    return true;
}

// ////////////////////////////////////////////////////////////////////////
// Game Finding
bool NETfindGame(bool asynchronously)
{
    memset(NetPlay.games, 0, sizeof(NetPlay.games));
    return NetSystem::StartDiscovery();
}

DWORD NETgetGameFlagsUnjoined(uint32_t gameid, uint32_t flag)
{
    const NetSession* session = NetSystem::GetDiscoveredGame(gameid);
    if (session && flag < 4)
        return session->flags[flag];
    return 0;
}

// ////////////////////////////////////////////////////////////////////////
// Game Hosting/Joining
bool NEThostGame(char* SessionName, char* PlayerName, 
                 DWORD one, DWORD two, DWORD three, DWORD four, uint32_t plyrs)
{
    if (!NetSystem::HostSession(SessionName, PlayerName, plyrs))
        return false;
    
    NetSystem::SetSessionFlag(0, one);
    NetSystem::SetSessionFlag(1, two);
    NetSystem::SetSessionFlag(2, three);
    NetSystem::SetSessionFlag(3, four);
    
    NetPlay.bHost = true;
    NetPlay.dpidPlayer = NetSystem::GetLocalPlayerID();
    
    // Copy player info
    const NetPlayer* local = NetSystem::GetPlayer(NetPlay.dpidPlayer);
    if (local)
    {
        strncpy(NetPlay.players[0].name, local->name, StringSize - 1);
        NetPlay.players[0].dpid = NetPlay.dpidPlayer;
        NetPlay.players[0].bHost = true;
    }
    
    NetPlay.playercount = 1;
    
    DebugTrace("NETPLAY: hosting game '{}'\n", SessionName);
    return true;
}

bool NETjoinGame(NETPLAY_GUID guidSessionInstance, char* playername)
{
    // Find the session with matching GUID (stored in first discovered game for now)
    // In reality, we'd search through discovered games
    const NetSession* session = NetSystem::GetDiscoveredGame(0);
    if (!session)
        return false;
    
    if (!NetSystem::JoinSession(session, playername))
        return false;
    
    NetPlay.bHost = false;
    NetPlay.dpidPlayer = NetSystem::GetLocalPlayerID();
    NetPlay.playercount = NetSystem::GetPlayerCount();
    
    DebugTrace("NETPLAY: joined game as '{}'\n", playername);
    return true;
}

bool NEThaltJoining(void)
{
    NetSystem::SetSessionOpen(false);
    return true;
}

bool NETsetGameFlags(uint32_t flag, DWORD value)
{
    if (flag < 4)
    {
        NetSystem::SetSessionFlag(flag, value);
        return true;
    }
    return false;
}

// ////////////////////////////////////////////////////////////////////////
// Player Functions (from NetUsers.cpp - included here for simplicity)
bool NETuseNetwork(bool val)
{
    NetPlay.bComms = val;
    return true;
}

uint32_t NETplayerInfo(NETPLAY_GUID* guidinstance)
{
    return NetSystem::GetPlayerCount();
}

bool NETchangePlayerName(uint32_t dpid, char* newName)
{
    if (dpid == NetPlay.dpidPlayer)
        return NetSystem::SetPlayerName(newName);
    return false;
}

// ////////////////////////////////////////////////////////////////////////
// Player Data (simplified - stores locally only)
static std::unique_ptr<uint8_t[]> pSingleUserData;
static DWORD userDataSize = 0;

bool NETgetLocalPlayerData(DPID dpid, void* pData, DWORD* pSize)
{
    if (!NetPlay.bComms || !pSingleUserData)
        return false;

    if (*pSize >= userDataSize)
    {
        memcpy(pData, pSingleUserData.get(), userDataSize);
        *pSize = userDataSize;
        return true;
    }
    return false;
}

bool NETgetGlobalPlayerData(DPID dpid, void* pData, DWORD* pSize)
{
    return NETgetLocalPlayerData(dpid, pData, pSize);
}

bool NETsetLocalPlayerData(DPID dpid, void* pData, DWORD size)
{
    if (userDataSize == 0 && size > 0)
    {
        pSingleUserData = std::make_unique<uint8_t[]>(size);
        userDataSize = size;
    }
    if (pSingleUserData && size <= userDataSize)
    {
        memcpy(pSingleUserData.get(), pData, size);
        return true;
    }
    return false;
}

bool NETsetGlobalPlayerData(DPID dpid, void* pData, DWORD size)
{
    return NETsetLocalPlayerData(dpid, pData, size);
}

// ////////////////////////////////////////////////////////////////////////
// Connection setup stubs (previously in NetProv.cpp)
// These are no longer needed with WinSock2 - just return success

bool NETsetupTCPIP(void** lpCon, const char* ipAddress)
{
    // With NetSystem, TCP/IP is always available
    // The IP address is used when joining, not during setup
    return true;
}

bool NETsetupModem(void** lpCon, char* modemName, uint32_t lineNumber)
{
    // Modem connections not supported in modern implementation
    DebugTrace("NETsetupModem: Modem connections are deprecated\n");
    return false;
}

bool NETsetupSerial(void** lpCon, DWORD baud, DWORD stopBits, DWORD parity, DWORD flow, DWORD port)
{
    // Serial connections not supported in modern implementation
    DebugTrace("NETsetupSerial: Serial connections are deprecated\n");
    return false;
}

// ////////////////////////////////////////////////////////////////////////
// Update function - call from game loop
void NETupdate(void)
{
    NetSystem::Update();
}

// ////////////////////////////////////////////////////////////////////////
// Logging functions
static bool g_loggingEnabled = false;

bool NETstartLogging(void)
{
    g_loggingEnabled = true;
    NetSystem::EnableLogging(true);
    return true;
}

bool NETstopLogging(void)
{
    g_loggingEnabled = false;
    NetSystem::EnableLogging(false);
    return true;
}

bool NETlogEntry(const char* str, uint32_t a, uint32_t b)
{
    if (g_loggingEnabled)
    {
        DebugTrace("NET: {} {} {}\n", str, a, b);
    }
    return true;
}

// ////////////////////////////////////////////////////////////////////////
// Encryption functions
// Simple XOR-based encryption for compatibility

bool NETsetKey(uint32_t c1, uint32_t c2, uint32_t c3, uint32_t c4)
{
    NetPlay.cryptKey[0] = c1;
    NetPlay.cryptKey[1] = c2;
    NetPlay.cryptKey[2] = c3;
    NetPlay.cryptKey[3] = c4;
    NetSystem::SetEncryptionKey(c1, c2, c3, c4);
    return true;
}

NETMSG* NETmanglePacket(NETMSG* msg)
{
    if (!NetPlay.bEncryptAllPackets || msg->type == AUDIOMSG)
        return msg;
    
    // Mark as encrypted
    msg->type = static_cast<unsigned char>(msg->type + ENCRYPTFLAG);
    
    // Simple XOR encryption of body
    uint32_t* data = reinterpret_cast<uint32_t*>(msg->body);
    uint32_t words = msg->size / sizeof(uint32_t);
    for (uint32_t i = 0; i < words; i++)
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
    uint32_t* data = reinterpret_cast<uint32_t*>(msg->body);
    uint32_t words = msg->size / sizeof(uint32_t);
    for (uint32_t i = 0; i < words; i++)
    {
        data[i] ^= NetPlay.cryptKey[i % 4];
    }
}

bool NETmangleData(long* input, long* result, uint32_t dataSize)
{
    uint32_t words = dataSize / sizeof(long);
    for (uint32_t i = 0; i < words; i++)
    {
        result[i] = input[i] ^ static_cast<long>(NetPlay.cryptKey[i % 4]);
    }
    return true;
}

bool NETunmangleData(long* input, long* result, uint32_t dataSize)
{
    // XOR is symmetric
    return NETmangleData(input, result, dataSize);
}
