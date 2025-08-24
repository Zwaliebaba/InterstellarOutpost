#include "pch.h"
#include "pieTexture.h"
#include "dx6TexMan.h"
#include "piedef.h"
#include "pieState.h"
#include "tex.h"
#ifdef INC_GLIDE
	#include "3dfxText.h"
#endif

/*
 *	Local Definitions
 */

using TEXTURE_STATE = struct _textureState
{
  UDWORD lastPageDownloaded;
  UDWORD texPage;
};

/*
 *	Local Variables
 */

TEXTURE_STATE textureStates;

/*
 *	Local ProtoTypes
 */

/*
 *	Source
 */

BOOL pie_Download8bitTexturePage(void* bitmap, UWORD Width, UWORD Height) { return TRUE; }

BOOL pie_Reload8bitTexturePage(void* bitmap, UWORD Width, UWORD Height, SDWORD index) { return dtm_ReLoadTexture(index); }

UDWORD pie_GetLastPageDownloaded(void) { return _TEX_INDEX; }
