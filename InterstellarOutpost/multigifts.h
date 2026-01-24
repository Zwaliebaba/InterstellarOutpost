#pragma once

#include "NetPlayStub.h"
#include "StructureDef.h"

extern void requestAlliance(uint8_t from, uint8_t to, BOOL prop, BOOL allowAudio);
extern void breakAlliance(uint8_t p1, uint8_t p2, BOOL prop, BOOL allowAudio);
extern void formAlliance(uint8_t p1, uint8_t p2, BOOL prop, BOOL allowAudio);
extern void sendAlliance(uint8_t from, uint8_t to, uint8_t state, SDWORD value);
extern BOOL recvAlliance(NETMSG* pMsg, BOOL allowAudio);

extern BOOL sendGift(UDWORD type, UDWORD to);
extern BOOL recvGift(NETMSG* pMsg);

extern void technologyGiveAway(const STRUCTURE* pS);
extern void recvMultiPlayerRandomArtifacts(NETMSG* pMsg);
extern void addMultiPlayerRandomArtifacts(UDWORD quantity, SDWORD type);
extern void processMultiPlayerArtifacts(void);

extern void giftArtifact(UDWORD owner, UDWORD x, UDWORD y);

// deathmatch stuff
extern BOOL addOilDrum(UDWORD count);
extern void giftPower(UDWORD from, UDWORD to, BOOL send);

#define RADAR_GIFT		1
#define DROID_GIFT		2
#define RESEARCH_GIFT	3
#define POWER_GIFT		4
#define STRUCTURE_GIFT		5
