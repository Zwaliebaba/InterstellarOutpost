#include "pch.h"
#include "ivisdef.h"
#include "dx6TexMan.h"
#include "bug.h"
#include "ivispatch.h"
#include "rendmode.h"
#include "tex.h"
#include "d3drender.h"
#include "Renderer.h"

static void texInitPage(iTexPage* psPage, const char* filename, iBool bResource)
{
  strcpy(psPage->name, filename);
  psPage->bResource = bResource;
  psPage->pNativeTexture = nullptr;
  psPage->width = 0;
  psPage->height = 0;
}

static int texFindPage(const char* filename)
{
  for (int i = 0; i < _TEX_INDEX; i++)
    if (_stricmp(filename, _TEX_PAGE[i].name) == 0)
      return i;

  return -1;
}

//*************************************************************************

iTexPage _TEX_PAGE[iV_TEX_MAX];

//*************************************************************************

int _TEX_INDEX;

//*************************************************************************

int pie_FindTexturePage(const char* filename)
{
  return texFindPage(filename);
}

int pie_AddNativeTextureToTexPages(IDirect3DTexture9* pTexture, uint32_t width, uint32_t height, const char* filename, int type, iBool bResource)
{
  int i = texFindPage(filename);
  const bool bReuse = (i >= 0);
  if (!bReuse)
  {
    i = _TEX_INDEX;
    if (_TEX_INDEX >= iV_TEX_MAX)
    {
      iV_DEBUG1("tex[TexLoad] = too many texture pages '%s'\n", filename);
      return -1;
    }
  }

  texInitPage(&_TEX_PAGE[i], filename, bResource);
  _TEX_PAGE[i].pNativeTexture = pTexture;
  _TEX_PAGE[i].width = width;
  _TEX_PAGE[i].height = height;

  // dtm_* is the DX9 texture manager; in DX12 mode the page is held by the
  // DX12 draw layer instead, so skip it.
  if (Renderer::GetRenderMode() != Renderer::RenderMode::DX12 &&
      rendSurface.usr >= REND_D3D_RGB && rendSurface.usr <= REND_D3D_REF)
  {
    if (dtm_SetNativeTexturePage(i, pTexture, width, height) == false)
    {
      DebugTrace("pie_AddNativeTextureToTexPages: dtm_SetNativeTexturePage failed for '{}' slot {}\n", filename, i);
      return -1;
    }
  }

  if (!bReuse)
    _TEX_INDEX++;

  DebugTrace("pie_AddNativeTextureToTexPages: '{}' -> slot {} ({}x{}, {})\n",
             filename, i, width, height, bReuse ? "reused" : "new");
  return i;
}

void pie_TexShutDown(void)
{
  int i = 0;

  while (i < _TEX_INDEX)
  {
    _TEX_PAGE[i].pNativeTexture = nullptr;
    i++;
  }

  DebugTrace("pie_TexShutDown successful\n");
}

void pie_TexInit(void)
{
  int i = 0;

  while (i < _TEX_INDEX)
  {
    _TEX_PAGE[i].pNativeTexture = nullptr;
    _TEX_PAGE[i].width = 0;
    _TEX_PAGE[i].height = 0;
    i++;
  }
}

// Return TRUE if the given value is 2^n.
bool iV_IsPower2(uint32_t Value)
{
  int Bits = 0;

  while (Value)
  {
    if (Value & 1)
      Bits++;
    Value = Value >> 1;
  }

  if (Bits != 1)
    return false;

  return true;
}
