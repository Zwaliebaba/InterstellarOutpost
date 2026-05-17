/*
 * pieMode.h
 *
 * renderer control for pumpkin library functions.
 *
 */

#ifndef _pieMode_h
#define _pieMode_h

#include "pieTypes.h"

/*
 *	Global Definitions
 */

using CLEAR_MODE = enum CLEAR_MODE
{
  CLEAR_OFF,
  CLEAR_OFF_AND_NO_BUFFER_DOWNLOAD,
  CLEAR_BLACK,
  CLEAR_FOG,
};

/*
 *	Global ProtoTypes
 */

bool pie_Initialize(int32_t mode);
void pie_ShutDown(void);
void pie_ScreenFlip(CLEAR_MODE ClearMode);
void pie_GlobalRenderBegin();
void pie_GlobalRenderEnd();
uint32_t pie_GetResScalingFactor(void);

#endif // 
