#pragma once

#include "NetPlayStub.h"
#include "StructureDef.h"

void requestAlliance(uint8_t from, uint8_t to, bool prop, bool allowAudio);
void breakAlliance(uint8_t p1, uint8_t p2, bool prop, bool allowAudio);
void formAlliance(uint8_t p1, uint8_t p2, bool prop, bool allowAudio);
void sendAlliance(uint8_t from, uint8_t to, uint8_t state, SDWORD value);
bool recvAlliance(NETMSG* pMsg, bool allowAudio);

bool sendGift(UDWORD type, UDWORD to);
bool recvGift(NETMSG* pMsg);

void technologyGiveAway(const STRUCTURE* pS);
void recvMultiPlayerRandomArtifacts(NETMSG* pMsg);
void addMultiPlayerRandomArtifacts(UDWORD quantity, SDWORD type);
void processMultiPlayerArtifacts(void);

void giftArtifact(UDWORD owner, UDWORD x, UDWORD y);

// deathmatch stuff
bool addOilDrum(UDWORD count);
void giftPower(UDWORD from, UDWORD to, bool send);

#define RADAR_GIFT		1
#define DROID_GIFT		2
#define RESEARCH_GIFT	3
#define POWER_GIFT		4
#define STRUCTURE_GIFT		5
