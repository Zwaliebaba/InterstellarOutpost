#ifndef _advvis_h
#define _advvis_h

#include "base.h"

void avInformOfChange(int32_t x, int32_t y);
void avUpdateTiles(void);
uint32_t avGetObjLightLevel(BASE_OBJECT* psObj, uint32_t origLevel);
void avGetStats(uint32_t* considered, uint32_t* ignored, uint32_t* calculated);
void setRevealStatus(bool val);
bool getRevealStatus(void);
void preProcessVisibility(void);
void avSetStatus(bool var);

#endif
