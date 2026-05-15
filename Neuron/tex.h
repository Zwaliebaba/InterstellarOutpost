#ifndef _tex_
#define _tex_

#include "ivi.h"

struct IDirect3DTexture9;

//*************************************************************************

#define iV_TEX_MAX		48

#define iV_TEX_TYPE_DDS		1

//*************************************************************************

#define iV_TEXPAGE(i)    ((iTexPage *) (&_TEX_PAGE[(i)]))
#define iV_TEXWIDTH(i)   (_TEX_PAGE[(i)].width)
#define iV_TEXHEIGHT(i)  (_TEX_PAGE[(i)].height)
#define iV_TEXNAME(i)    ((char *) (&_TEX_PAGE[(i)].name))

//*************************************************************************

using iTexPage = struct
{
  char name[80];
  int bResource;       // Was page provided by resource handler?
  IDirect3DTexture9* pNativeTexture;
  UDWORD width;
  UDWORD height;
};

//*************************************************************************
extern int _TEX_INDEX;
extern iTexPage _TEX_PAGE[iV_TEX_MAX];

//*************************************************************************

extern int pie_AddNativeTextureToTexPages(IDirect3DTexture9* pTexture, UDWORD width, UDWORD height, const char* filename, int type, iBool bResource);
extern int  pie_FindTexturePage(const char* filename);
extern void pie_TexInit(void);
extern void pie_TexShutDown(void);

extern BOOL iV_IsPower2(UDWORD Value);

#endif
