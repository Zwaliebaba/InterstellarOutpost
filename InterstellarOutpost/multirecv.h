#pragma once

#include "NetPlayStub.h"

bool recvDroid(NETMSG* pMsg);
bool recvDroidInfo(NETMSG* pMsg);
bool recvDestroyDroid(NETMSG* pMsg);
bool recvGroupOrder(NETMSG* pMsg);
bool recvDroidMove(NETMSG* pMsg);
bool receiveWholeDroid(NETMSG* pMsg);
bool recvDestroyStructure(NETMSG* pMsg);
//extern BOOL RecvBuild				(NETMSG *pMsg);
bool recvBuildStarted(NETMSG* pMsg);
bool recvBuildFinished(NETMSG* pMsg);
//extern BOOL receiveWholeStructure	(NETMSG *pMsg);
bool recvTemplate(NETMSG* pMsg);
bool recvDestroyFeature(NETMSG* pMsg);
bool recvDemolishFinished(NETMSG* pMsg);
bool recvPing(NETMSG* pMsg);
bool recvRequestDroid(NETMSG* pMsg);
bool recvTextMessage(NETMSG* pMsg);
//extern BOOL recvDroidWaypoint		(NETMSG *pMsg);
bool recvDroidSecondary(NETMSG* pMsg);
bool recvDroidSecondaryAll(NETMSG* pMsg);
bool recvDroidEmbark(NETMSG* pMsg);
bool recvDroidDisEmbark(NETMSG* pMsg);
//extern BOOL recvCommandDroid		(NETMSG *pMsg);
bool recvDroidCheck(NETMSG* pMsg);
bool recvStructureCheck(NETMSG* pMsg);
bool recvPowerCheck(NETMSG* pMsg);
bool recvAlliance(NETMSG* pMsg, bool allowAudio);
//extern BOOL multiPlayerRequest		(NETMSG *pMsg);
bool recvColourRequest(NETMSG* pMsg);
bool sendWholeDroid(DROID* pD, DPID dest);
void recvOptions(NETMSG* pMsg);
void sendOptions(DPID dest, uint32_t play);
bool recvScoreSubmission(NETMSG* pMsg);
bool recvDestroyExtra(NETMSG* pMsg);
bool recvAudioMsg(NETMSG* pMsg);
bool recvHappyVtol(NETMSG* pMsg);
bool recvVtolRearm(NETMSG* pMsg);
bool recvResearchStatus(NETMSG* pMsg);
bool recvLasSat(NETMSG* pMsg);
bool recvMapFileRequested(NETMSG* pMsg);
