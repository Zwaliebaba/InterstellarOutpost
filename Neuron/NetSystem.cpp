/*
 * NetSystem.cpp
 *
 * WinSock2 UDP networking implementation.
 * Replaces DirectPlay with modern socket-based networking.
 */
#include "pch.h"
#include "NetSystem.h"
#include "GTime.h"
#include <algorithm>

#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif

//-----------------------------------------------------------------------------
// Module State
//-----------------------------------------------------------------------------

static BOOL g_initialized = FALSE;
static BOOL g_logging = FALSE;

// Sockets
static SOCKET g_socket = INVALID_SOCKET;
static SOCKET g_broadcastSocket = INVALID_SOCKET;
static UWORD g_port = NET_DEFAULT_PORT;

// Session state
static BOOL g_inSession = FALSE;
static BOOL g_isHost = FALSE;
static NetSession g_currentSession = {};
static BOOL g_sessionOpen = TRUE;

// Local player
static NetPlayerID g_localPlayerID = NET_INVALID_PLAYER;
static char g_localPlayerName[NET_STRING_SIZE] = {};

// Players
static NetPlayer g_players[NET_MAX_PLAYERS] = {};
static UDWORD g_playerCount = 0;

// Discovered games
static NetSession g_discoveredGames[NET_MAX_GAMES] = {};
static UDWORD g_discoveredGameCount = 0;
static BOOL g_discovering = FALSE;
static UDWORD g_lastDiscoveryTime = 0;

// Message queue
#define NET_MESSAGE_QUEUE_SIZE 64
static NetMessage g_messageQueue[NET_MESSAGE_QUEUE_SIZE] = {};
static UDWORD g_messageQueueHead = 0;
static UDWORD g_messageQueueTail = 0;

// Reliable message tracking
#define NET_RELIABLE_BUFFER_SIZE 32
struct ReliableMessage
{
    NetMessage msg;
    sockaddr_in dest;
    UDWORD sendTime;
    UDWORD retryCount;
    BOOL pending;
};
static ReliableMessage g_reliableOutgoing[NET_RELIABLE_BUFFER_SIZE] = {};
static uint32_t g_sequenceNumber = 1;

// Statistics
static NetStats g_stats = {};

// Callbacks
static NetPlayerCallback g_playerCallback = nullptr;
static NetMessageCallback g_messageCallback = nullptr;

// Encryption
static BOOL g_encryptionEnabled = FALSE;
static UDWORD g_encryptKey[4] = {};

//-----------------------------------------------------------------------------
// Logging Helper
//-----------------------------------------------------------------------------

static void NetLog(const char* fmt, ...)
{
    if (!g_logging) return;
    char buffer[512];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);
    DBPRINTF(("NetSystem: %s\n", buffer));
}

//-----------------------------------------------------------------------------
// Socket Implementation
//-----------------------------------------------------------------------------

static BOOL InitSockets()
{
    g_socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (g_socket == INVALID_SOCKET)
        return FALSE;
    
    u_long nonBlocking = 1;
    ioctlsocket(g_socket, FIONBIO, &nonBlocking);
    
    sockaddr_in addr = {};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(g_port);
    
    if (bind(g_socket, (sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR)
    {
        closesocket(g_socket);
        g_socket = INVALID_SOCKET;
        return FALSE;
    }
    
    // Broadcast socket
    g_broadcastSocket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (g_broadcastSocket != INVALID_SOCKET)
    {
        BOOL broadcast = TRUE;
        setsockopt(g_broadcastSocket, SOL_SOCKET, SO_BROADCAST, (char*)&broadcast, sizeof(broadcast));
        ioctlsocket(g_broadcastSocket, FIONBIO, &nonBlocking);
        addr.sin_port = htons(NET_BROADCAST_PORT);
        if (bind(g_broadcastSocket, (sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR)
        {
            closesocket(g_broadcastSocket);
            g_broadcastSocket = INVALID_SOCKET;
        }
    }
    return TRUE;
}

static void CloseSockets()
{
    if (g_socket != INVALID_SOCKET) { closesocket(g_socket); g_socket = INVALID_SOCKET; }
    if (g_broadcastSocket != INVALID_SOCKET) { closesocket(g_broadcastSocket); g_broadcastSocket = INVALID_SOCKET; }
}

static BOOL RawSend(const sockaddr_in* dest, const void* data, UDWORD size)
{
    if (g_socket == INVALID_SOCKET || !dest) return FALSE;
    int sent = sendto(g_socket, (const char*)data, size, 0, (const sockaddr*)dest, sizeof(sockaddr_in));
    if (sent > 0) { g_stats.bytesSent += sent; g_stats.packetsSent++; return TRUE; }
    return FALSE;
}

static BOOL SendToPlayer(NetPlayerID player, const NetMessage* msg)
{
    if (player >= NET_MAX_PLAYERS || !g_players[player].isConnected) return FALSE;
    return RawSend(&g_players[player].address, msg, msg->header.size);
}

//-----------------------------------------------------------------------------
// Player Management
//-----------------------------------------------------------------------------

static NetPlayerID DoAddPlayer(const char* name, const sockaddr_in* address, BOOL isHost)
{
    for (NetPlayerID i = 0; i < NET_MAX_PLAYERS; i++)
    {
        if (!g_players[i].isConnected)
        {
            g_players[i].id = i;
            strncpy(g_players[i].name, name, NET_STRING_SIZE - 1);
            if (address) g_players[i].address = *address;
            g_players[i].isHost = isHost;
            g_players[i].isConnected = TRUE;
            g_players[i].lastPingTime = gameTime;
            g_playerCount++;
            if (g_playerCallback) g_playerCallback(i, TRUE);
            NetLog("Player %d '%s' joined", i, name);
            return i;
        }
    }
    return NET_INVALID_PLAYER;
}

static void DoRemovePlayer(NetPlayerID player)
{
    if (player >= NET_MAX_PLAYERS || !g_players[player].isConnected) return;
    NetLog("Player %d '%s' left", player, g_players[player].name);
    if (g_playerCallback) g_playerCallback(player, FALSE);
    memset(&g_players[player], 0, sizeof(NetPlayer));
    g_playerCount--;
}

//-----------------------------------------------------------------------------
// Message Queue
//-----------------------------------------------------------------------------

static void DoQueueMessage(const NetMessage* msg)
{
    UDWORD nextHead = (g_messageQueueHead + 1) % NET_MESSAGE_QUEUE_SIZE;
    if (nextHead == g_messageQueueTail)
    {
        g_messageQueueTail = (g_messageQueueTail + 1) % NET_MESSAGE_QUEUE_SIZE;
        g_stats.messagesDropped++;
    }
    g_messageQueue[g_messageQueueHead] = *msg;
    g_messageQueueHead = nextHead;
}

//-----------------------------------------------------------------------------
// Packet Processing
//-----------------------------------------------------------------------------

static void ProcessPackets()
{
    char buffer[sizeof(NetMessage)];
    sockaddr_in sender;
    int senderLen = sizeof(sender);
    
    while (g_socket != INVALID_SOCKET)
    {
        int received = recvfrom(g_socket, buffer, sizeof(buffer), 0, (sockaddr*)&sender, &senderLen);
        if (received == SOCKET_ERROR) break;
        if (received < (int)sizeof(NetMessageHeader)) continue;
        
        g_stats.bytesReceived += received;
        g_stats.packetsReceived++;
        
        NetMessage* msg = (NetMessage*)buffer;
        
        switch (msg->header.type)
        {
            case NET_MSG_USER:
                DoQueueMessage(msg);
                if (g_messageCallback) g_messageCallback(msg->header.sender, msg->body, msg->header.size - sizeof(NetMessageHeader));
                break;
                
            case NET_MSG_DISCOVERY_REQ:
                if (g_isHost && g_sessionOpen)
                {
                    NetMessage resp = {};
                    resp.header.type = NET_MSG_DISCOVERY_RESP;
                    resp.header.size = sizeof(NetMessageHeader) + sizeof(NetSession);
                    memcpy(resp.body, &g_currentSession, sizeof(NetSession));
                    RawSend(&sender, &resp, resp.header.size);
                }
                break;
                
            case NET_MSG_DISCOVERY_RESP:
                if (g_discovering && g_discoveredGameCount < NET_MAX_GAMES)
                {
                    NetSession* session = (NetSession*)msg->body;
                    session->hostAddress = sender;
                    g_discoveredGames[g_discoveredGameCount++] = *session;
                    NetLog("Discovered game '%s'", session->name);
                }
                break;
                
            case NET_MSG_JOIN_REQ:
                if (g_isHost && g_sessionOpen && g_playerCount < g_currentSession.maxPlayers)
                {
                    const char* playerName = msg->body;
                    NetPlayerID newPlayer = DoAddPlayer(playerName, &sender, FALSE);
                    
                    NetMessage resp = {};
                    resp.header.type = NET_MSG_JOIN_RESP;
                    resp.header.size = sizeof(NetMessageHeader) + 1 + sizeof(NetSession) + sizeof(NetPlayerID);
                    resp.body[0] = (newPlayer != NET_INVALID_PLAYER) ? 1 : 0;
                    memcpy(resp.body + 1, &g_currentSession, sizeof(NetSession));
                    memcpy(resp.body + 1 + sizeof(NetSession), &newPlayer, sizeof(NetPlayerID));
                    RawSend(&sender, &resp, resp.header.size);
                    
                    g_currentSession.playerCount = g_playerCount;
                }
                break;
                
            case NET_MSG_JOIN_RESP:
                if (!g_inSession && msg->body[0] == 1)
                {
                    memcpy(&g_currentSession, msg->body + 1, sizeof(NetSession));
                    memcpy(&g_localPlayerID, msg->body + 1 + sizeof(NetSession), sizeof(NetPlayerID));
                    
                    g_players[g_localPlayerID].id = g_localPlayerID;
                    strncpy(g_players[g_localPlayerID].name, g_localPlayerName, NET_STRING_SIZE - 1);
                    g_players[g_localPlayerID].isConnected = TRUE;
                    g_playerCount++;
                    
                    g_players[NET_HOST_PLAYER].id = NET_HOST_PLAYER;
                    strncpy(g_players[NET_HOST_PLAYER].name, g_currentSession.hostName, NET_STRING_SIZE - 1);
                    g_players[NET_HOST_PLAYER].address = g_currentSession.hostAddress;
                    g_players[NET_HOST_PLAYER].isHost = TRUE;
                    g_players[NET_HOST_PLAYER].isConnected = TRUE;
                    g_playerCount++;
                    
                    g_inSession = TRUE;
                    g_isHost = FALSE;
                    g_discovering = FALSE;
                    NetLog("Joined session '%s' as player %d", g_currentSession.name, g_localPlayerID);
                }
                break;
                
            case NET_MSG_DISCONNECT:
                DoRemovePlayer(msg->header.sender);
                break;
        }
    }
}

//-----------------------------------------------------------------------------
// NetSystem Public API
//-----------------------------------------------------------------------------

namespace NetSystem
{

BOOL Initialize(UWORD port)
{
    if (g_initialized) return TRUE;
    
    g_port = port;
    
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) return FALSE;
    if (!InitSockets()) { WSACleanup(); return FALSE; }
    
    memset(g_players, 0, sizeof(g_players));
    memset(g_discoveredGames, 0, sizeof(g_discoveredGames));
    memset(&g_stats, 0, sizeof(g_stats));
    memset(&g_currentSession, 0, sizeof(g_currentSession));
    
    g_playerCount = 0;
    g_discoveredGameCount = 0;
    g_inSession = FALSE;
    g_isHost = FALSE;
    g_localPlayerID = NET_INVALID_PLAYER;
    g_messageQueueHead = 0;
    g_messageQueueTail = 0;
    g_sequenceNumber = 1;
    
    g_initialized = TRUE;
    NetLog("Initialized on port %d", port);
    return TRUE;
}

void Shutdown()
{
    if (!g_initialized) return;
    LeaveSession();
    CloseSockets();
    WSACleanup();
    g_initialized = FALSE;
    NetLog("Shutdown complete");
}

BOOL IsInitialized() { return g_initialized; }

BOOL HostSession(const char* sessionName, const char* playerName, UDWORD maxPlayers)
{
    if (!g_initialized || g_inSession) return FALSE;
    
    memset(&g_currentSession, 0, sizeof(g_currentSession));
    g_currentSession.id = (NetSessionID)(gameTime ^ (UDWORD)time(nullptr));
    strncpy(g_currentSession.name, sessionName, NET_STRING_SIZE - 1);
    strncpy(g_currentSession.hostName, playerName, NET_STRING_SIZE - 1);
    g_currentSession.maxPlayers = (maxPlayers < NET_MAX_PLAYERS) ? maxPlayers : NET_MAX_PLAYERS;
    g_currentSession.playerCount = 1;
    g_currentSession.isOpen = TRUE;
    
    strncpy(g_localPlayerName, playerName, NET_STRING_SIZE - 1);
    g_localPlayerID = DoAddPlayer(playerName, nullptr, TRUE);
    
    g_isHost = TRUE;
    g_inSession = TRUE;
    g_sessionOpen = TRUE;
    
    NetLog("Hosting session '%s' as '%s'", sessionName, playerName);
    return TRUE;
}

void SetSessionFlag(UDWORD index, UDWORD value) { if (index < 4) g_currentSession.flags[index] = value; }
UDWORD GetSessionFlag(UDWORD index) { return (index < 4) ? g_currentSession.flags[index] : 0; }
void SetSessionOpen(BOOL open) { g_sessionOpen = open; g_currentSession.isOpen = open; }
BOOL IsSessionOpen() { return g_sessionOpen; }

BOOL StartDiscovery()
{
    if (!g_initialized) return FALSE;
    g_discoveredGameCount = 0;
    g_discovering = TRUE;
    g_lastDiscoveryTime = 0;
    NetLog("Started game discovery");
    return TRUE;
}

void StopDiscovery() { g_discovering = FALSE; }
UDWORD GetDiscoveredGameCount() { return g_discoveredGameCount; }
const NetSession* GetDiscoveredGame(UDWORD index) { return (index < g_discoveredGameCount) ? &g_discoveredGames[index] : nullptr; }

BOOL JoinSession(const NetSession* session, const char* playerName)
{
    if (!session) return FALSE;
    char ip[32];
    sprintf(ip, "%d.%d.%d.%d", 
        session->hostAddress.sin_addr.S_un.S_un_b.s_b1,
        session->hostAddress.sin_addr.S_un.S_un_b.s_b2,
        session->hostAddress.sin_addr.S_un.S_un_b.s_b3,
        session->hostAddress.sin_addr.S_un.S_un_b.s_b4);
    return JoinSessionByIP(ip, ntohs(session->hostAddress.sin_port), playerName);
}

BOOL JoinSessionByIP(const char* ipAddress, UWORD port, const char* playerName)
{
    if (!g_initialized || g_inSession) return FALSE;
    
    NetMessage msg = {};
    msg.header.type = NET_MSG_JOIN_REQ;
    msg.header.size = sizeof(NetMessageHeader) + NET_STRING_SIZE;
    strncpy(msg.body, playerName, NET_STRING_SIZE - 1);
    
    sockaddr_in hostAddr = {};
    hostAddr.sin_family = AF_INET;
    hostAddr.sin_port = htons(port);
    inet_pton(AF_INET, ipAddress, &hostAddr.sin_addr);
    
    strncpy(g_localPlayerName, playerName, NET_STRING_SIZE - 1);
    g_currentSession.hostAddress = hostAddr;
    
    if (!RawSend(&hostAddr, &msg, msg.header.size)) return FALSE;
    NetLog("Sent join request to %s:%d", ipAddress, port);
    return TRUE;
}

BOOL IsInSession() { return g_inSession; }
BOOL IsHost() { return g_isHost; }
const NetSession* GetCurrentSession() { return g_inSession ? &g_currentSession : nullptr; }

void LeaveSession()
{
    if (!g_inSession) return;
    
    NetMessage msg = {};
    msg.header.type = NET_MSG_DISCONNECT;
    msg.header.size = sizeof(NetMessageHeader);
    msg.header.sender = g_localPlayerID;
    Broadcast(&msg, sizeof(NetMessageHeader), FALSE);
    
    memset(g_players, 0, sizeof(g_players));
    g_playerCount = 0;
    g_inSession = FALSE;
    g_isHost = FALSE;
    g_localPlayerID = NET_INVALID_PLAYER;
    NetLog("Left session");
}

NetPlayerID GetLocalPlayerID() { return g_localPlayerID; }
UDWORD GetPlayerCount() { return g_playerCount; }
const NetPlayer* GetPlayer(NetPlayerID id) { return (id < NET_MAX_PLAYERS && g_players[id].isConnected) ? &g_players[id] : nullptr; }

const NetPlayer* GetPlayerByIndex(UDWORD index)
{
    UDWORD count = 0;
    for (UDWORD i = 0; i < NET_MAX_PLAYERS; i++)
        if (g_players[i].isConnected && count++ == index)
            return &g_players[i];
    return nullptr;
}

BOOL SetPlayerName(const char* name)
{
    if (!name || g_localPlayerID == NET_INVALID_PLAYER) return FALSE;
    strncpy(g_localPlayerName, name, NET_STRING_SIZE - 1);
    strncpy(g_players[g_localPlayerID].name, name, NET_STRING_SIZE - 1);
    return TRUE;
}

BOOL KickPlayer(NetPlayerID player)
{
    if (!g_isHost || player == g_localPlayerID || player >= NET_MAX_PLAYERS) return FALSE;
    NetMessage msg = {};
    msg.header.type = NET_MSG_DISCONNECT;
    msg.header.size = sizeof(NetMessageHeader);
    SendToPlayer(player, &msg);
    DoRemovePlayer(player);
    return TRUE;
}

BOOL Send(NetPlayerID player, const void* data, UDWORD size, BOOL reliable)
{
    if (!g_inSession || !data || size == 0 || size > NET_MAX_MESSAGE_SIZE) return FALSE;
    
    NetMessage msg = {};
    msg.header.type = NET_MSG_USER;
    msg.header.size = sizeof(NetMessageHeader) + size;
    msg.header.sender = g_localPlayerID;
    msg.header.flags = reliable ? NET_FLAG_RELIABLE : 0;
    memcpy(msg.body, data, size);
    
    return SendToPlayer(player, &msg);
}

BOOL Broadcast(const void* data, UDWORD size, BOOL reliable)
{
    if (!g_inSession || !data || size == 0) return FALSE;
    BOOL success = TRUE;
    for (UDWORD i = 0; i < NET_MAX_PLAYERS; i++)
        if (g_players[i].isConnected && i != g_localPlayerID)
            if (!Send(i, data, size, reliable)) success = FALSE;
    return success;
}

BOOL Receive(NetPlayerID* sender, void* data, UDWORD* size)
{
    if (g_messageQueueHead == g_messageQueueTail) return FALSE;
    
    NetMessage* msg = &g_messageQueue[g_messageQueueTail];
    if (sender) *sender = msg->header.sender;
    if (size) *size = msg->header.size - sizeof(NetMessageHeader);
    if (data && *size > 0) memcpy(data, msg->body, *size);
    
    g_messageQueueTail = (g_messageQueueTail + 1) % NET_MESSAGE_QUEUE_SIZE;
    return TRUE;
}

BOOL HasPendingMessages() { return g_messageQueueHead != g_messageQueueTail; }

void Update()
{
    if (!g_initialized) return;
    
    ProcessPackets();
    
    if (g_discovering && gameTime - g_lastDiscoveryTime > NET_DISCOVERY_INTERVAL)
    {
        NetMessage msg = {};
        msg.header.type = NET_MSG_DISCOVERY_REQ;
        msg.header.size = sizeof(NetMessageHeader);
        
        sockaddr_in broadcast = {};
        broadcast.sin_family = AF_INET;
        broadcast.sin_port = htons(NET_BROADCAST_PORT);
        broadcast.sin_addr.s_addr = INADDR_BROADCAST;
        
        if (g_broadcastSocket != INVALID_SOCKET)
            sendto(g_broadcastSocket, (char*)&msg, msg.header.size, 0, (sockaddr*)&broadcast, sizeof(broadcast));
        
        g_lastDiscoveryTime = gameTime;
    }
}

void SetPlayerCallback(NetPlayerCallback callback) { g_playerCallback = callback; }
void SetMessageCallback(NetMessageCallback callback) { g_messageCallback = callback; }
const NetStats* GetStats() { return &g_stats; }
UDWORD GetPing(NetPlayerID player) { return (player < NET_MAX_PLAYERS) ? g_players[player].latency : 0; }

void SetEncryptionKey(UDWORD k0, UDWORD k1, UDWORD k2, UDWORD k3)
{
    g_encryptKey[0] = k0; g_encryptKey[1] = k1; g_encryptKey[2] = k2; g_encryptKey[3] = k3;
}

void EnableEncryption(BOOL enable) { g_encryptionEnabled = enable; }
void EnableLogging(BOOL enable) { g_logging = enable; }

} // namespace NetSystem
