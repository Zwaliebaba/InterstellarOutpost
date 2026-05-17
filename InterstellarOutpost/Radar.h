#ifndef _radar_h
#define _radar_h

#include "pieTypes.h"

void setTileRadarColour(UDWORD tileNumber, DWORD argb);

#define RGB_ENTRIES	3
#define MAX_RADARZOOM 2

//#define RADAR_POSITION_AT_ZOOM

/* Radar.h */
void resetRadarRedraw(void);
bool InitRadar(void);
bool ShutdownRadar(void);
void drawRadar(void);
void CalcRadarPosition(UDWORD mX, UDWORD mY, UDWORD* PosX, UDWORD* PosY);
void worldPosToRadarPos(UDWORD wX, UDWORD wY, SDWORD* rX, SDWORD* rY);
void SetRadarStrobe(UDWORD x, UDWORD y);
void SetRadarZoom(UWORD ZoomLevel);
UDWORD GetRadarZoom(void);
bool CoordInRadar(int x, int y);
void GetRadarPlayerPos(UDWORD* XPos, UDWORD* YPos);
void downloadAtStartOfFrame(void);

//#define RADAR_ROT	1


#endif
