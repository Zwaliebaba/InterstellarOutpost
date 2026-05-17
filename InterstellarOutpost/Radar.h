#ifndef _radar_h
#define _radar_h

#include "pieTypes.h"

void setTileRadarColour(uint32_t tileNumber, DWORD argb);

#define RGB_ENTRIES	3
#define MAX_RADARZOOM 2

//#define RADAR_POSITION_AT_ZOOM

/* Radar.h */
void resetRadarRedraw(void);
bool InitRadar(void);
bool ShutdownRadar(void);
void drawRadar(void);
void CalcRadarPosition(uint32_t mX, uint32_t mY, uint32_t* PosX, uint32_t* PosY);
void worldPosToRadarPos(uint32_t wX, uint32_t wY, int32_t* rX, int32_t* rY);
void SetRadarStrobe(uint32_t x, uint32_t y);
void SetRadarZoom(uint16_t ZoomLevel);
uint32_t GetRadarZoom(void);
bool CoordInRadar(int x, int y);
void GetRadarPlayerPos(uint32_t* XPos, uint32_t* YPos);
void downloadAtStartOfFrame(void);

//#define RADAR_ROT	1


#endif
