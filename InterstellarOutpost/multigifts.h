#pragma once

#include "NetPlayStub.h"
#include "StructureDef.h"

void requestAlliance(uint8_t from, uint8_t to, BOOL prop, BOOL allowAudio);
void breakAlliance(uint8_t p1, uint8_t p2, BOOL prop, BOOL allowAudio);
void formAlliance(uint8_t p1, uint8_t p2, BOOL prop, BOOL allowAudio);
void sendAlliance(uint8_t from, uint8_t to, uint8_t state, SDWORD value);
BOOL recvAlliance(NETMSG* pMsg, BOOL allowAudio);

BOOL sendGift(UDWORD type, UDWORD to);
BOOL recvGift(NETMSG* pMsg);

void technologyGiveAway(const STRUCTURE* pS);
void recvMultiPlayerRandomArtifacts(NETMSG* pMsg);
void addMultiPlayerRandomArtifacts(UDWORD quantity, SDWORD type);
void processMultiPlayerArtifacts(void);

void giftArtifact(UDWORD owner, UDWORD x, UDWORD y);

// deathmatch stuff
BOOL addOilDrum(UDWORD count);
void giftPower(UDWORD from, UDWORD to, BOOL send);

#define RADAR_GIFT		1
#define DROID_GIFT		2
#define RESEARCH_GIFT	3
#define POWER_GIFT		4
#define STRUCTURE_GIFT		5
