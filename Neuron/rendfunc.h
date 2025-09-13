#pragma once

#include "piedef.h"

//*************************************************************************
// functions accessed dirtectly from rendmode
//*************************************************************************
extern void iV_SetMousePointer(IMAGEFILE* ImageFile, UWORD ImageID);
extern void DownLoadRadar(unsigned char* buffer);

extern UDWORD iV_GetMouseFrame(void);

