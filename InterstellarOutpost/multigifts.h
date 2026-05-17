#pragma once

#include "NetPlayStub.h"
#include "StructureDef.h"

void requestAlliance(uint8_t from, uint8_t to, bool prop, bool allowAudio);
void breakAlliance(uint8_t p1, uint8_t p2, bool prop, bool allowAudio);
void formAlliance(uint8_t p1, uint8_t p2, bool prop, bool allowAudio);
void sendAlliance(uint8_t from, uint8_t to, uint8_t state, int32_t value);
bool recvAlliance(NETMSG* pMsg, bool allowAudio);

bool sendGift(uint32_t type, uint32_t to);
bool recvGift(NETMSG* pMsg);

void technologyGiveAway(const STRUCTURE* pS);
void recvMultiPlayerRandomArtifacts(NETMSG* pMsg);
void addMultiPlayerRandomArtifacts(uint32_t quantity, int32_t type);
void processMultiPlayerArtifacts(void);

void giftArtifact(uint32_t owner, uint32_t x, uint32_t y);

// deathmatch stuff
bool addOilDrum(uint32_t count);
void giftPower(uint32_t from, uint32_t to, bool send);

#define RADAR_GIFT		1
#define DROID_GIFT		2
#define RESEARCH_GIFT	3
#define POWER_GIFT		4
#define STRUCTURE_GIFT		5
