#ifndef _tex_
#define _tex_

#include "ivi.h"

struct IDirect3DTexture9;

//*************************************************************************


#define iV_TEX_MAX		48

#define iV_TEX_TYPE_PCX		0
#define iV_TEX_TYPE_DDS		1


//*************************************************************************

#define iV_TEXTEX(i)		((iTexture *) (&_TEX_PAGE[(i)].tex))
#define iV_TEXPAGE(i)	((iTexPage *) (&_TEX_PAGE[(i)]))
#define iV_TEXBMP(i)		((iBitmap *) (&_TEX_PAGE[(i)].tex.bmp))
#define iV_TEXWIDTH(i)	(_TEX_PAGE[(i)].tex.width)
#define iV_TEXHEIGHT(i) (_TEX_PAGE[(i)].tex.height)
#define iV_TEXNAME(i)	((char *) (&_TEX_PAGE[(i)].name))
#define iV_TEXTYPE(i)	(_TEX_PAGE[(i)].type)

enum TEXPAGE_SOURCE : uint8_t
{
  TEXPAGE_SOURCE_PCX = 0,
  TEXPAGE_SOURCE_DDS = 1,
};

//*************************************************************************

using iTexPage = struct
{
  iTexture tex;
  uint8 type;
  uint8 source;
  char name[80];
  int textPage3dfx;	// what page number is it on 3dfx - not the same thing
  int bResource;		// Was page provided by resource handler?
  IDirect3DTexture9* pNativeTexture;
};

//*************************************************************************
extern int _TEX_INDEX;
extern iTexPage _TEX_PAGE[iV_TEX_MAX];

//*************************************************************************

extern int iV_TexLoad(const char* path, const char* filename, int type, iBool palkeep, iBool bColourKeyed);
extern int iV_TexLoadNew(char* path, char* filename, int type, iBool palkeep, iBool bColourKeyed);
extern int pie_ReloadTexPage(char* filename, uint8_t* pBuffer);
extern int pie_AddBMPtoTexPages(iSprite* s, const char* filename, int type, iBool bColourKeyed, iBool bResource);
extern int pie_AddNativeTextureToTexPages(IDirect3DTexture9* pTexture, UDWORD width, UDWORD height, const char* filename, int type, iBool bResource);
extern void pie_TexInit(void);

//*************************************************************************

extern void pie_TexShutDown(void);

extern BOOL iV_IsPower2(UDWORD Value);

BOOL FindTextureNumber(UDWORD TexNum, int* TexPage);

#endif
