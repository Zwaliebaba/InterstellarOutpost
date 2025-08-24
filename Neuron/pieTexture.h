#pragma once
#include "piedef.h"

extern BOOL pie_Download8bitTexturePage(void* bitmap, UWORD Width, UWORD Height);//assumes 256*256 page
extern BOOL pie_Reload8bitTexturePage(void* bitmap, UWORD Width, UWORD Height, SDWORD index);
extern UDWORD pie_GetLastPageDownloaded(void);
