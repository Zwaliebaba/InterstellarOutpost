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

extern BOOL pie_Initialize(SDWORD mode);
extern void pie_ShutDown(void);
extern void pie_ScreenFlip(CLEAR_MODE ClearMode);
extern void pie_GlobalRenderBegin();
extern void pie_GlobalRenderEnd();
extern UDWORD pie_GetResScalingFactor(void);

#endif // 
