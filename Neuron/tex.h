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

struct iTexPage
{
  char name[80];
  int bResource;       // Was page provided by resource handler?
  IDirect3DTexture9* pNativeTexture;
  uint32_t width;
  uint32_t height;
};

//*************************************************************************
extern int _TEX_INDEX;
extern iTexPage _TEX_PAGE[iV_TEX_MAX];

//*************************************************************************

int pie_AddNativeTextureToTexPages(IDirect3DTexture9* pTexture, uint32_t width, uint32_t height, const char* filename, int type, iBool bResource);
int  pie_FindTexturePage(const char* filename);
void pie_TexInit(void);
void pie_TexShutDown(void);

bool iV_IsPower2(uint32_t Value);

#endif
