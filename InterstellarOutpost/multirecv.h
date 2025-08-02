#pragma once

#include "Netplay.h"

extern BOOL recvDroid(const NETMSG* pMsg);
extern BOOL recvDroidInfo(const NETMSG* pMsg);
extern BOOL recvDestroyDroid(const NETMSG* pMsg);
extern BOOL recvGroupOrder(const NETMSG* pMsg);
extern BOOL recvDroidMove(const NETMSG* pMsg);
extern BOOL receiveWholeDroid(const NETMSG* pMsg);
extern BOOL recvDestroyStructure(NETMSG* pMsg);
//extern BOOL RecvBuild				(NETMSG *pMsg);
extern BOOL recvBuildStarted(NETMSG* pMsg);
extern BOOL recvBuildFinished(NETMSG* pMsg);
//extern BOOL receiveWholeStructure	(NETMSG *pMsg);
extern BOOL recvTemplate(const NETMSG* pMsg);
extern BOOL recvDestroyFeature(const NETMSG* pMsg);
extern BOOL recvDemolishFinished(NETMSG* pMsg);
extern BOOL recvPing(NETMSG* pMsg);
extern BOOL recvRequestDroid(const NETMSG* pMsg);
extern BOOL recvTextMessage(const NETMSG* pMsg);
//extern BOOL recvDroidWaypoint		(NETMSG *pMsg);
extern BOOL recvDroidSecondary(const NETMSG* pMsg);
extern BOOL recvDroidSecondaryAll(const NETMSG* pMsg);
extern BOOL recvDroidEmbark(const NETMSG* pMsg);
extern BOOL recvDroidDisEmbark(const NETMSG* pMsg);
//extern BOOL recvCommandDroid		(NETMSG *pMsg);
extern BOOL recvDroidCheck(NETMSG* pMsg);
extern BOOL recvStructureCheck(NETMSG* pMsg);
extern BOOL recvPowerCheck(NETMSG* pMsg);
extern BOOL recvAlliance(NETMSG* pMsg, BOOL allowAudio);
//extern BOOL multiPlayerRequest		(NETMSG *pMsg);
extern BOOL recvColourRequest(NETMSG* pMsg);
extern BOOL sendWholeDroid(const DROID* pD, DPID dest);
//extern BOOL sendWholeStructure		(STRUCTURE *pS, DPID dest);
extern void recvOptions(NETMSG* pMsg);
extern VOID sendOptions(DPID dest, UDWORD play);
extern BOOL recvScoreSubmission(NETMSG* pMsg);
extern BOOL recvDestroyExtra(const NETMSG* pMsg);
extern BOOL recvAudioMsg(NETMSG* pMsg);
extern BOOL recvHappyVtol(const NETMSG* pMsg);
extern BOOL recvVtolRearm(const NETMSG* pMsg);
extern BOOL recvResearchStatus(const NETMSG* pMsg);
extern BOOL recvLasSat(NETMSG* pMsg);
extern BOOL recvMapFileData(NETMSG* pMsg);
extern BOOL recvMapFileRequested(const NETMSG* pMsg);
