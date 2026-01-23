/*
 * NetSystem.h
 *
 * Modern UDP networking system replacing DirectPlay.
 * Provides session discovery, player management, and message passing.
 */
#pragma once

#include "pieTypes.h"

#pragma comment(lib, "Ws2_32.lib")

//-----------------------------------------------------------------------------
// Network Constants
//-----------------------------------------------------------------------------

#define NET_MAX_PLAYERS         8
#define NET_MAX_GAMES           12
#define NET_MAX_MESSAGE_SIZE    8000
#define NET_STRING_SIZE         64
#define NET_DEFAULT_PORT        2100
#define NET_BROADCAST_PORT      2101
#define NET_DISCOVERY_INTERVAL  1000    // ms between discovery broadcasts

//-----------------------------------------------------------------------------
// Network IDs
//-----------------------------------------------------------------------------

using NetPlayerID = UDWORD;
using NetSessionID = UDWORD;

#define NET_INVALID_PLAYER      ((NetPlayerID)-1)
#define NET_ALL_PLAYERS         ((NetPlayerID)-2)
#define NET_HOST_PLAYER         ((NetPlayerID)0)

//-----------------------------------------------------------------------------
// Message Types (internal)
//-----------------------------------------------------------------------------

enum NetMessageType : uint8_t
{
    NET_MSG_USER = 0,           // User game message
    NET_MSG_DISCOVERY_REQ,      // Looking for games
    NET_MSG_DISCOVERY_RESP,     // Game info response
    NET_MSG_JOIN_REQ,           // Request to join game
    NET_MSG_JOIN_RESP,          // Join response (accept/reject)
    NET_MSG_PLAYER_JOINED,      // Broadcast: player joined
    NET_MSG_PLAYER_LEFT,        // Broadcast: player left
    NET_MSG_PING,               // Keep-alive ping
    NET_MSG_PONG,               // Keep-alive response
    NET_MSG_RELIABLE,           // Reliable message wrapper
    NET_MSG_ACK,                // Acknowledgment
    NET_MSG_DISCONNECT,         // Clean disconnect
};

//-----------------------------------------------------------------------------
// Network Message Header
//-----------------------------------------------------------------------------

#pragma pack(push, 1)
struct NetMessageHeader
{
    uint16_t size;              // Total message size including header
    uint8_t type;               // NetMessageType
    uint8_t flags;              // Message flags
    NetPlayerID sender;         // Sender player ID
    uint32_t sequence;          // Sequence number for reliable messages
};

struct NetMessage
{
    NetMessageHeader header;
    char body[NET_MAX_MESSAGE_SIZE];
};
#pragma pack(pop)

// Message flags
#define NET_FLAG_RELIABLE       0x01
#define NET_FLAG_ENCRYPTED      0x02
#define NET_FLAG_BROADCAST      0x04

//-----------------------------------------------------------------------------
// Player Information
//-----------------------------------------------------------------------------

struct NetPlayer
{
    NetPlayerID id;
    char name[NET_STRING_SIZE];
    sockaddr_in address;
    BOOL isHost;
    BOOL isConnected;
    UDWORD lastPingTime;
    UDWORD latency;
};

//-----------------------------------------------------------------------------
// Game Session Information
//-----------------------------------------------------------------------------

struct NetSession
{
    NetSessionID id;
    char name[NET_STRING_SIZE];
    char hostName[NET_STRING_SIZE];
    sockaddr_in hostAddress;
    UDWORD playerCount;
    UDWORD maxPlayers;
    UDWORD flags[4];            // Custom game flags
    BOOL isOpen;                // Accepting new players
};

//-----------------------------------------------------------------------------
// Network Statistics
//-----------------------------------------------------------------------------

struct NetStats
{
    UDWORD bytesSent;
    UDWORD bytesReceived;
    UDWORD packetsSent;
    UDWORD packetsReceived;
    UDWORD messagesDropped;
    UDWORD averageLatency;
};

//-----------------------------------------------------------------------------
// Callback Types
//-----------------------------------------------------------------------------

using NetPlayerCallback = void(*)(NetPlayerID player, BOOL joined);
using NetMessageCallback = void(*)(NetPlayerID sender, const void* data, UDWORD size);

//-----------------------------------------------------------------------------
// NetSystem Namespace - Public API
//-----------------------------------------------------------------------------

namespace NetSystem
{
    //-------------------------------------------------------------------------
    // Lifecycle
    //-------------------------------------------------------------------------
    
    BOOL Initialize(UWORD port = NET_DEFAULT_PORT);
    void Shutdown();
    BOOL IsInitialized();
    
    //-------------------------------------------------------------------------
    // Session Management (Host)
    //-------------------------------------------------------------------------
    
    // Host a new game session
    BOOL HostSession(const char* sessionName, const char* playerName, 
                     UDWORD maxPlayers = NET_MAX_PLAYERS);
    
    // Set custom game flags (visible to other players before joining)
    void SetSessionFlag(UDWORD index, UDWORD value);
    UDWORD GetSessionFlag(UDWORD index);
    
    // Control whether new players can join
    void SetSessionOpen(BOOL open);
    BOOL IsSessionOpen();
    
    //-------------------------------------------------------------------------
    // Session Management (Client)
    //-------------------------------------------------------------------------
    
    // Find games on LAN (results populate over time via callback)
    BOOL StartDiscovery();
    void StopDiscovery();
    
    // Get discovered games
    UDWORD GetDiscoveredGameCount();
    const NetSession* GetDiscoveredGame(UDWORD index);
    
    // Join a discovered game
    BOOL JoinSession(const NetSession* session, const char* playerName);
    
    // Join by direct IP address
    BOOL JoinSessionByIP(const char* ipAddress, UWORD port, const char* playerName);
    
    //-------------------------------------------------------------------------
    // Session State
    //-------------------------------------------------------------------------
    
    BOOL IsInSession();
    BOOL IsHost();
    const NetSession* GetCurrentSession();
    
    // Leave the current session
    void LeaveSession();
    
    //-------------------------------------------------------------------------
    // Player Management
    //-------------------------------------------------------------------------
    
    NetPlayerID GetLocalPlayerID();
    UDWORD GetPlayerCount();
    const NetPlayer* GetPlayer(NetPlayerID id);
    const NetPlayer* GetPlayerByIndex(UDWORD index);
    
    // Change local player name
    BOOL SetPlayerName(const char* name);
    
    // Kick a player (host only)
    BOOL KickPlayer(NetPlayerID player);
    
    //-------------------------------------------------------------------------
    // Messaging
    //-------------------------------------------------------------------------
    
    // Send message to specific player
    BOOL Send(NetPlayerID player, const void* data, UDWORD size, BOOL reliable = FALSE);
    
    // Broadcast to all players
    BOOL Broadcast(const void* data, UDWORD size, BOOL reliable = FALSE);
    
    // Receive next message (returns FALSE if no message available)
    BOOL Receive(NetPlayerID* sender, void* data, UDWORD* size);
    
    // Check if messages are waiting
    BOOL HasPendingMessages();
    
    //-------------------------------------------------------------------------
    // Update (call once per frame)
    //-------------------------------------------------------------------------
    
    void Update();
    
    //-------------------------------------------------------------------------
    // Callbacks
    //-------------------------------------------------------------------------
    
    void SetPlayerCallback(NetPlayerCallback callback);
    void SetMessageCallback(NetMessageCallback callback);
    
    //-------------------------------------------------------------------------
    // Statistics
    //-------------------------------------------------------------------------
    
    const NetStats* GetStats();
    UDWORD GetPing(NetPlayerID player);
    
    //-------------------------------------------------------------------------
    // Encryption
    //-------------------------------------------------------------------------
    
    void SetEncryptionKey(UDWORD k0, UDWORD k1, UDWORD k2, UDWORD k3);
    void EnableEncryption(BOOL enable);
    
    //-------------------------------------------------------------------------
    // Logging/Debug
    //-------------------------------------------------------------------------
    
    void EnableLogging(BOOL enable);

} // namespace NetSystem
