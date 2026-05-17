#ifndef _advvis_h
#define _advvis_h

#include "base.h"

void avInformOfChange(SDWORD x, SDWORD y);
void avUpdateTiles(void);
UDWORD avGetObjLightLevel(BASE_OBJECT* psObj, UDWORD origLevel);
void avGetStats(UDWORD* considered, UDWORD* ignored, UDWORD* calculated);
void setRevealStatus(bool val);
bool getRevealStatus(void);
void preProcessVisibility(void);
void avSetStatus(bool var);

#endif
