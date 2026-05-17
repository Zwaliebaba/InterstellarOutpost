#pragma once

#include "NetPlayStub.h"

BOOL recvDroid(NETMSG* pMsg);
BOOL recvDroidInfo(NETMSG* pMsg);
BOOL recvDestroyDroid(NETMSG* pMsg);
BOOL recvGroupOrder(NETMSG* pMsg);
BOOL recvDroidMove(NETMSG* pMsg);
BOOL receiveWholeDroid(NETMSG* pMsg);
BOOL recvDestroyStructure(NETMSG* pMsg);
//extern BOOL RecvBuild				(NETMSG *pMsg);
BOOL recvBuildStarted(NETMSG* pMsg);
BOOL recvBuildFinished(NETMSG* pMsg);
//extern BOOL receiveWholeStructure	(NETMSG *pMsg);
BOOL recvTemplate(NETMSG* pMsg);
BOOL recvDestroyFeature(NETMSG* pMsg);
BOOL recvDemolishFinished(NETMSG* pMsg);
BOOL recvPing(NETMSG* pMsg);
BOOL recvRequestDroid(NETMSG* pMsg);
BOOL recvTextMessage(NETMSG* pMsg);
//extern BOOL recvDroidWaypoint		(NETMSG *pMsg);
BOOL recvDroidSecondary(NETMSG* pMsg);
BOOL recvDroidSecondaryAll(NETMSG* pMsg);
BOOL recvDroidEmbark(NETMSG* pMsg);
BOOL recvDroidDisEmbark(NETMSG* pMsg);
//extern BOOL recvCommandDroid		(NETMSG *pMsg);
BOOL recvDroidCheck(NETMSG* pMsg);
BOOL recvStructureCheck(NETMSG* pMsg);
BOOL recvPowerCheck(NETMSG* pMsg);
BOOL recvAlliance(NETMSG* pMsg, BOOL allowAudio);
//extern BOOL multiPlayerRequest		(NETMSG *pMsg);
BOOL recvColourRequest(NETMSG* pMsg);
BOOL sendWholeDroid(DROID* pD, DPID dest);
void recvOptions(NETMSG* pMsg);
void sendOptions(DPID dest, UDWORD play);
BOOL recvScoreSubmission(NETMSG* pMsg);
BOOL recvDestroyExtra(NETMSG* pMsg);
BOOL recvAudioMsg(NETMSG* pMsg);
BOOL recvHappyVtol(NETMSG* pMsg);
BOOL recvVtolRearm(NETMSG* pMsg);
BOOL recvResearchStatus(NETMSG* pMsg);
BOOL recvLasSat(NETMSG* pMsg);
BOOL recvMapFileRequested(NETMSG* pMsg);
