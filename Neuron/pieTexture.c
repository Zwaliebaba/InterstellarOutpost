#include "pch.h"
#include "pieTexture.h"
#include "dx6TexMan.h"
#include "piedef.h"
#include "tex.h"

typedef struct TEXTURE_STATE
{
  UDWORD lastPageDownloaded;
  UDWORD texPage;
} TEXTURE_STATE;

TEXTURE_STATE textureStates;

BOOL pie_Download8bitTexturePage(void* bitmap, UWORD Width, UWORD Height) { return TRUE; }

BOOL pie_Reload8bitTexturePage(void* bitmap, UWORD Width, UWORD Height, const SDWORD index) { return dtm_ReLoadTexture(index); }

UDWORD pie_GetLastPageDownloaded(void) { return _TEX_INDEX; }
