#include "pch.h"
#include "bug.h"
#include "rendmode.h"

iSurface rendSurface;

iSurface* iV_SurfaceCreate(uint32 flags, int width, int height, int xp, int yp, uint8* buffer)
{
  int i;

  ASSERT(buffer!=NULL);	// on playstation this MUST be null

  iSurface* s = NEW iSurface();
  s->flags = flags;
  s->xcentre = width >> 1;
  s->ycentre = height >> 1;
  s->xpshift = xp;
  s->ypshift = yp;
  s->width = width;
  s->height = height;
  s->size = width * height;
  s->buffer = buffer;
  for (i = 0; i < iV_SCANTABLE_MAX; i++)
    s->scantable[i] = i * width;

  s->clip.left = 0;
  s->clip.right = width - 1;
  s->clip.top = 0;
  s->clip.bottom = height - 1;

  iV_DEBUG2("vid[SurfaceCreate] = created surface width {}, height {}\n", width, height);

  return s;
}

// user must free s->buffer before calling
void iV_SurfaceDestroy(iSurface* s)
{
  delete s;
}

int iV_GetDisplayWidth(void) { return rendSurface.width; }

int iV_GetDisplayHeight(void) { return rendSurface.height; }
