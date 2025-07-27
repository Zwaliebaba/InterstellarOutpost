/*
 *  MetaServer Access Library
 *
 *      Used by Servers to advertise their existence 
 *      with a WAN MetaServer, or by LAN broadcast
 *
 *      Used by Clients to request lists of all known servers
 *
 *
 *  These #defines control what is enabled:
 *      LAN_PLAY_ENABLED
 *      WAN_PLAY_ENABLED
 *
 */

#ifndef _included_metaserver_h
#define _included_metaserver_h

#include "llist.h"

class Directory;
class NetSocket;
class NetSocketSession;

/*
 *  Basic stuff
 */

void MetaServer_Initialize();

bool MetaServer_SendDirectory(Directory* _directory, NetSocketSession* _socket);
bool MetaServer_SendToMetaServer(Directory* _directory);

void MetaServer_Connect(const char* _metaServerIp, int _port);
void MetaServer_Connect(const char* _metaServerIp, int _metaServerPort, int _port);
void MetaServer_Disconnect();
bool MetaServer_IsConnected();

/*
 *  Servers should use these functions to register their existence
 *  with a WAN Meta Server, or over LAN broadcast
 */

void MetaServer_SetServerProperties(Directory* _properties);

void MetaServer_StartRegisteringOverWAN();
void MetaServer_StartRegisteringOverLAN();

void MetaServer_StopRegisteringOverWAN();
void MetaServer_StopRegisteringOverLAN();

bool MetaServer_IsRegisteringOverWAN();
bool MetaServer_IsRegisteringOverLAN();

/*
 *  Client commands for requesting Server lists
 *  from a LAN broadcast, or a WAN MetaServer
 */

void MetaServer_SetClientProperties(Directory* _properties);
Directory* MetaServer_GetClientProperties();                                         // A copy is created and returned

void MetaServer_RequestServerListWAN(int _gameType);
bool MetaServer_HasReceivedListWAN();

/*
 *  Client commands for retrieving bits of Data from a MetaServer
 *  Eg TheTime, Latest Version, MOTD etc.
 *  Automatically sends requests when needed
 *
 */

Directory* MetaServer_RequestData(const char* _dataType, const char* _lang = nullptr);

int MetaServer_GetServerTTL();

void MetaServer_UpdateServerList(const char* _ip, int _port, bool _lanOrWan, Directory* _server);
void MetaServer_DelistServer(const char* _ip, int _port, Directory* _server);

void MetaServer_PurgeServerList();

// A copy is created and returned

LList<Directory*>* MetaServer_GetServerList(bool authRequired = false, bool wanServers = true, bool lanServers = true,
                                            int maxListSize = -1);                     // A copy is created and returned

// Reports bytes sent since last call

// Performs one iteration of a bubble-sort (into joinability order)

#endif
