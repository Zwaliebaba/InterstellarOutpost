#include "pch.h"
#include "ivi.h"
#include "pieclip.h"
#include "piedef.h"
#include "rendmode.h"
#include "DX12DrawLayer.h"

static bool bClipSpecular = true;
static uint32_t videoBufferWidth = 640, videoBufferHeight = 480;

// Arbitrary resolutions are supported. Values are only clamped to a sane
// range so the UI and renderer always have a usable buffer: the 2D UI needs
// at least 640x480, and the upper bound matches iV_SCANTABLE_MAX.
#define MIN_VIDEO_BUFFER_WIDTH   640
#define MIN_VIDEO_BUFFER_HEIGHT  480
#define MAX_VIDEO_BUFFER_WIDTH   7680
#define MAX_VIDEO_BUFFER_HEIGHT  4320

static int _xtclip_edge2d(iVertex* s1, iVertex* s2, iVertex* clip);
static int _ytclip_edge2d(iVertex* s1, iVertex* s2, iVertex* clip);
static int pie_ClipXT(PIEVERTEX* s1, PIEVERTEX* s2, PIEVERTEX* clip);
static int pie_ClipYT(PIEVERTEX* s1, PIEVERTEX* s2, PIEVERTEX* clip);

bool pie_SetVideoBufferWidth(uint32_t width)
{
  if (width < MIN_VIDEO_BUFFER_WIDTH)
    width = MIN_VIDEO_BUFFER_WIDTH;
  else if (width > MAX_VIDEO_BUFFER_WIDTH)
    width = MAX_VIDEO_BUFFER_WIDTH;

  videoBufferWidth = width;
  return (true);
}

bool pie_SetVideoBufferHeight(uint32_t height)
{
  if (height < MIN_VIDEO_BUFFER_HEIGHT)
    height = MIN_VIDEO_BUFFER_HEIGHT;
  else if (height > MAX_VIDEO_BUFFER_HEIGHT)
    height = MAX_VIDEO_BUFFER_HEIGHT;

  videoBufferHeight = height;
  return (true);
}

uint32_t pie_GetVideoBufferWidth(void) { return (videoBufferWidth); }

uint32_t pie_GetVideoBufferHeight(void) { return (videoBufferHeight); }

void pie_Set2DClip(int x0, int y0, int x1, int y1)
{
  static bool bFirstCall = true;
  if (bFirstCall)
  {
    DebugTrace("pie_Set2DClip: Initial clip region set to ({},{})-({},{})\n", x0, y0, x1, y1);
    bFirstCall = false;
  }

  rendSurface.clip.left = x0;
  rendSurface.clip.top = y0;
  rendSurface.clip.right = x1;
  rendSurface.clip.bottom = y1;

  // DX12: the GPU rasterizer does the clipping -- feed the clip region to the
  // hardware scissor rectangle.
  DX12DrawLayer::SetScissor(x0, y0, x1, y1);
}

//*************************************************************************

int pie_PolyClipTex2D(int npoints, iVertex* points, iVertex* clip)

{
  static iVertex xclip[iV_POLY_MAX_POINTS + 4];
  int n1, n, i;

  iVertex* p0 = &points[0];
  iVertex* p1 = &points[1];

  for (i = 0, n1 = 0; i < npoints; i++, p0++, p1++)
  {
    if (i == (npoints - 1))
      p1 = &points[0];

    if ((p0->x == 1 << 15) || (p0->y == -1 << 15))//check for invalid points jps19aug97
      return 0;

    n1 += _xtclip_edge2d(p0, p1, &xclip[n1]);
  }

  p0 = &xclip[0];
  p1 = &xclip[1];

  for (i = 0, n = 0; i < n1; p0++, p1++, i++)
  {
    if (i == (n1 - 1))
      p1 = &xclip[0];
    n += _ytclip_edge2d(p0, p1, &clip[n]);
  }

  return n;
}

//*************************************************************************
// New clipper that clips rgb lighting values
int pie_ClipTextured(int npoints, PIEVERTEX* points, PIEVERTEX* clip, bool bSpecular)

{
  static PIEVERTEX xclip[iV_POLY_MAX_POINTS + 4];
  int n1, n, i;
  int validPoints = 0;

  bClipSpecular = bSpecular;

  PIEVERTEX* p0 = &points[0];
  PIEVERTEX* p1 = &points[1];

  // First pass: count valid points and check if polygon is entirely invalid
  for (i = 0; i < npoints; i++)
  {
    // Check for LONG_WAY coordinates (invalid/off-screen vertices)
    if (points[i].sx != (1 << 15) && points[i].sy != (1 << 15) && 
        points[i].sx != -(1 << 15) && points[i].sy != -(1 << 15))
      validPoints++;
  }

  // If no valid points, reject the entire polygon
  if (validPoints == 0)
    return 0;

  // If some points are invalid, reject the polygon (can't properly clip with invalid vertices)
  // This is safer than trying to clip with LONG_WAY values which would produce garbage
  if (validPoints < npoints)
    return 0;

  p0 = &points[0];
  p1 = &points[1];

  for (i = 0, n1 = 0; i < npoints; i++, p0++, p1++)
  {
    if (i == (npoints - 1))
      p1 = &points[0];

    n1 += pie_ClipXT(p0, p1, &xclip[n1]);
  }

  p0 = &xclip[0];
  p1 = &xclip[1];

  for (i = 0, n = 0; i < n1; p0++, p1++, i++)
  {
    if (i == (n1 - 1))
      p1 = &xclip[0];
    n += pie_ClipYT(p0, p1, &clip[n]);
  }

  return n;
}

//*************************************************************************
/* Alex - much faster tri clipper - won't clip owt else tho' */
int pie_ClipTexturedTriangleFast(PIEVERTEX* v1, PIEVERTEX* v2, PIEVERTEX* v3, PIEVERTEX* clipped, bool bSpecular)
{
  static PIEVERTEX xClip[iV_POLY_MAX_POINTS + 4];	// plus 4 hopefully is limit?
  static PIEVERTEX* p0,* p1;
  uint32_t numAll;
  uint32_t i;

  bClipSpecular = bSpecular;

  uint32_t numPreY = 0;
  if ((v1->sx > LONG_TEST) || (v1->sy > LONG_TEST))
    /* bomb out for out of range points */
    return (0);
  numPreY += pie_ClipXT(v1, v2, &xClip[numPreY]);

  if ((v2->sx > LONG_TEST) || (v2->sy > LONG_TEST))
    /* bomb out for out of range points */
    return (0);
  numPreY += pie_ClipXT(v2, v3, &xClip[numPreY]);

  if ((v3->sx > LONG_TEST) || (v3->sy > LONG_TEST))
    /* bomb out for out of range points */
    return (0);
  numPreY += pie_ClipXT(v3, v1, &xClip[numPreY]);

  /* We've now clipped against x axis - now for Y */

  p0 = &xClip[0];
  p1 = &xClip[1];

  for (i = 0, numAll = 0; i < numPreY; p0++, p1++, i++)
  {
    if (i == (numPreY - 1))
      p1 = &xClip[0];
    numAll += pie_ClipYT(p0, p1, &clipped[numAll]);
  }

  return numAll;
}

//*************************************************************************

static int _xtclip_edge2d(iVertex* s1, iVertex* s2, iVertex* clip)

{
  int dx;
  int32 t;

  int n = 1;

  if (s2->x >= s1->x)
  {
    if (s1->x < rendSurface.clip.left)
    {
      if (s2->x <= rendSurface.clip.left)
        return 0;

      dx = s2->x - s1->x;

      if (dx != 0)
        clip->y = s1->y + (s2->y - s1->y) * (rendSurface.clip.left - s1->x) / dx;
      else
        clip->y = s1->y;

      clip->x = rendSurface.clip.left;

      // clip uv
      t = ((clip->x - s1->x) << iV_DIVSHIFT) / dx;

      clip->u = s1->u + ((t * (s2->u - s1->u)) >> iV_DIVSHIFT);
      clip->v = s1->v + ((t * (s2->v - s1->v)) >> iV_DIVSHIFT);
      clip->g = s1->g + ((t * (s2->g - s1->g)) >> iV_DIVSHIFT);
      clip->z = s1->z + ((t * (s2->z - s1->z)) >> iV_DIVSHIFT);
    }
    else
      *clip = *s1;

    if (s2->x > rendSurface.clip.right)
    {
      if (s1->x > rendSurface.clip.right)
        return 0;

      clip++;

      dx = s2->x - s1->x;

      if (dx != 0)
        clip->y = s2->y - (s2->y - s1->y) * (s2->x - rendSurface.clip.right) / dx;
      else
        clip->y = s2->y;

      clip->x = rendSurface.clip.right;

      // clip uv
      t = ((clip->x - s1->x) << iV_DIVSHIFT) / dx;
      clip->u = s1->u + ((t * (s2->u - s1->u)) >> iV_DIVSHIFT);
      clip->v = s1->v + ((t * (s2->v - s1->v)) >> iV_DIVSHIFT);
      clip->g = s1->g + ((t * (s2->g - s1->g)) >> iV_DIVSHIFT);
      clip->z = s1->z + ((t * (s2->z - s1->z)) >> iV_DIVSHIFT);

      n = 2;
    }

    return n;
  }
  if (s1->x > rendSurface.clip.right)
  {
    if (s2->x >= rendSurface.clip.right)
      return 0;

    dx = s1->x - s2->x;

    if (dx != 0)
      clip->y = s1->y - (s1->y - s2->y) * (s1->x - rendSurface.clip.right) / dx;
    else
      clip->y = s1->y;

    clip->x = rendSurface.clip.right;

    // clip uv
    t = ((clip->x - s1->x) << iV_DIVSHIFT) / dx;
    clip->u = s1->u + ((t * (s1->u - s2->u)) >> iV_DIVSHIFT);
    clip->v = s1->v + ((t * (s1->v - s2->v)) >> iV_DIVSHIFT);
    clip->g = s1->g + ((t * (s1->g - s2->g)) >> iV_DIVSHIFT);
    clip->z = s1->z + ((t * (s1->z - s2->z)) >> iV_DIVSHIFT);
  }
  else
    *clip = *s1;

  if (s2->x < rendSurface.clip.left)
  {
    if (s1->x < rendSurface.clip.left)
      return 0;

    clip++;

    dx = s1->x - s2->x;

    if (dx != 0)
      clip->y = s2->y + (s1->y - s2->y) * (rendSurface.clip.left - s2->x) / dx;
    else
      clip->y = s2->y;

    clip->x = rendSurface.clip.left;

    // clip uv
    t = ((clip->x - s1->x) << iV_DIVSHIFT) / dx;
    clip->u = s1->u + ((t * (s1->u - s2->u)) >> iV_DIVSHIFT);
    clip->v = s1->v + ((t * (s1->v - s2->v)) >> iV_DIVSHIFT);
    clip->g = s1->g + ((t * (s1->g - s2->g)) >> iV_DIVSHIFT);
    clip->z = s1->z + ((t * (s1->z - s2->z)) >> iV_DIVSHIFT);

    n = 2;
  }
  return n;
}

// New version that clips rgb lighting values
static int pie_ClipXT(PIEVERTEX* s1, PIEVERTEX* s2, PIEVERTEX* clip)

{
  int dx;
  int32 t;

  int n = 1;

  if (s2->sx >= s1->sx)
  {
    if (s1->sx < rendSurface.clip.left)
    {
      if (s2->sx <= rendSurface.clip.left)
        return 0;

      dx = s2->sx - s1->sx;

      if (dx != 0)
        clip->sy = s1->sy + (s2->sy - s1->sy) * (rendSurface.clip.left - s1->sx) / dx;
      else
        clip->sy = s1->sy;

      clip->sx = rendSurface.clip.left;

      // clip uv
      t = ((clip->sx - s1->sx) << iV_DIVSHIFT) / dx;

      clip->tu = s1->tu + ((t * (s2->tu - s1->tu)) >> iV_DIVSHIFT);
      clip->tv = s1->tv + ((t * (s2->tv - s1->tv)) >> iV_DIVSHIFT);
      clip->sz = s1->sz + ((t * (s2->sz - s1->sz)) >> iV_DIVSHIFT);
      clip->light.byte.r = s1->light.byte.r + ((t * (s2->light.byte.r - s1->light.byte.r)) >> iV_DIVSHIFT);
      clip->light.byte.g = s1->light.byte.g + ((t * (s2->light.byte.g - s1->light.byte.g)) >> iV_DIVSHIFT);
      clip->light.byte.b = s1->light.byte.b + ((t * (s2->light.byte.b - s1->light.byte.b)) >> iV_DIVSHIFT);
      clip->light.byte.a = s1->light.byte.a + ((t * (s2->light.byte.a - s1->light.byte.a)) >> iV_DIVSHIFT);
      if (bClipSpecular)
      {
        clip->specular.byte.r = s1->specular.byte.r + ((t * (s2->specular.byte.r - s1->specular.byte.r)) >> iV_DIVSHIFT);
        clip->specular.byte.g = s1->specular.byte.g + ((t * (s2->specular.byte.g - s1->specular.byte.g)) >> iV_DIVSHIFT);
        clip->specular.byte.b = s1->specular.byte.b + ((t * (s2->specular.byte.b - s1->specular.byte.b)) >> iV_DIVSHIFT);
        clip->specular.byte.a = s1->specular.byte.a + ((t * (s2->specular.byte.a - s1->specular.byte.a)) >> iV_DIVSHIFT);
      }
    }
    else
      *clip = *s1;

    if (s2->sx > rendSurface.clip.right)
    {
      if (s1->sx > rendSurface.clip.right)
        return 0;

      clip++;

      dx = s2->sx - s1->sx;

      if (dx != 0)
        clip->sy = s2->sy - (s2->sy - s1->sy) * (s2->sx - rendSurface.clip.right) / dx;
      else
        clip->sy = s2->sy;

      clip->sx = rendSurface.clip.right;

      // clip uv
      t = ((clip->sx - s1->sx) << iV_DIVSHIFT) / dx;
      clip->tu = s1->tu + ((t * (s2->tu - s1->tu)) >> iV_DIVSHIFT);
      clip->tv = s1->tv + ((t * (s2->tv - s1->tv)) >> iV_DIVSHIFT);
      clip->sz = s1->sz + ((t * (s2->sz - s1->sz)) >> iV_DIVSHIFT);
      clip->light.byte.r = s1->light.byte.r + ((t * (s2->light.byte.r - s1->light.byte.r)) >> iV_DIVSHIFT);
      clip->light.byte.g = s1->light.byte.g + ((t * (s2->light.byte.g - s1->light.byte.g)) >> iV_DIVSHIFT);
      clip->light.byte.b = s1->light.byte.b + ((t * (s2->light.byte.b - s1->light.byte.b)) >> iV_DIVSHIFT);
      clip->light.byte.a = s1->light.byte.a + ((t * (s2->light.byte.a - s1->light.byte.a)) >> iV_DIVSHIFT);
      if (bClipSpecular)
      {
        clip->specular.byte.r = s1->specular.byte.r + ((t * (s2->specular.byte.r - s1->specular.byte.r)) >> iV_DIVSHIFT);
        clip->specular.byte.g = s1->specular.byte.g + ((t * (s2->specular.byte.g - s1->specular.byte.g)) >> iV_DIVSHIFT);
        clip->specular.byte.b = s1->specular.byte.b + ((t * (s2->specular.byte.b - s1->specular.byte.b)) >> iV_DIVSHIFT);
        clip->specular.byte.a = s1->specular.byte.a + ((t * (s2->specular.byte.a - s1->specular.byte.a)) >> iV_DIVSHIFT);
      }

      n = 2;
    }

    return n;
  }
  if (s1->sx > rendSurface.clip.right)
  {
    if (s2->sx >= rendSurface.clip.right)
      return 0;

    dx = s1->sx - s2->sx;

    if (dx != 0)
      clip->sy = s1->sy - (s1->sy - s2->sy) * (s1->sx - rendSurface.clip.right) / dx;
    else
      clip->sy = s1->sy;

    clip->sx = rendSurface.clip.right;

    // clip uv
    t = ((clip->sx - s1->sx) << iV_DIVSHIFT) / dx;
    clip->tu = s1->tu + ((t * (s1->tu - s2->tu)) >> iV_DIVSHIFT);
    clip->tv = s1->tv + ((t * (s1->tv - s2->tv)) >> iV_DIVSHIFT);
    clip->sz = s1->sz + ((t * (s1->sz - s2->sz)) >> iV_DIVSHIFT);
    clip->light.byte.r = s1->light.byte.r + ((t * (s1->light.byte.r - s2->light.byte.r)) >> iV_DIVSHIFT);
    clip->light.byte.g = s1->light.byte.g + ((t * (s1->light.byte.g - s2->light.byte.g)) >> iV_DIVSHIFT);
    clip->light.byte.b = s1->light.byte.b + ((t * (s1->light.byte.b - s2->light.byte.b)) >> iV_DIVSHIFT);
    clip->light.byte.a = s1->light.byte.a + ((t * (s1->light.byte.a - s2->light.byte.a)) >> iV_DIVSHIFT);
    if (bClipSpecular)
    {
      clip->specular.byte.r = s1->specular.byte.r + ((t * (s1->specular.byte.r - s2->specular.byte.r)) >> iV_DIVSHIFT);
      clip->specular.byte.g = s1->specular.byte.g + ((t * (s1->specular.byte.g - s2->specular.byte.g)) >> iV_DIVSHIFT);
      clip->specular.byte.b = s1->specular.byte.b + ((t * (s1->specular.byte.b - s2->specular.byte.b)) >> iV_DIVSHIFT);
      clip->specular.byte.a = s1->specular.byte.a + ((t * (s1->specular.byte.a - s2->specular.byte.a)) >> iV_DIVSHIFT);
    }
  }
  else
    *clip = *s1;

  if (s2->sx < rendSurface.clip.left)
  {
    if (s1->sx < rendSurface.clip.left)
      return 0;

    clip++;

    dx = s1->sx - s2->sx;

    if (dx != 0)
      clip->sy = s2->sy + (s1->sy - s2->sy) * (rendSurface.clip.left - s2->sx) / dx;
    else
      clip->sy = s2->sy;

    clip->sx = rendSurface.clip.left;

    // clip uv
    t = ((clip->sx - s1->sx) << iV_DIVSHIFT) / dx;
    clip->tu = s1->tu + ((t * (s1->tu - s2->tu)) >> iV_DIVSHIFT);
    clip->tv = s1->tv + ((t * (s1->tv - s2->tv)) >> iV_DIVSHIFT);
    clip->sz = s1->sz + ((t * (s1->sz - s2->sz)) >> iV_DIVSHIFT);
    clip->light.byte.r = s1->light.byte.r + ((t * (s1->light.byte.r - s2->light.byte.r)) >> iV_DIVSHIFT);
    clip->light.byte.g = s1->light.byte.g + ((t * (s1->light.byte.g - s2->light.byte.g)) >> iV_DIVSHIFT);
    clip->light.byte.b = s1->light.byte.b + ((t * (s1->light.byte.b - s2->light.byte.b)) >> iV_DIVSHIFT);
    clip->light.byte.a = s1->light.byte.a + ((t * (s1->light.byte.a - s2->light.byte.a)) >> iV_DIVSHIFT);
    if (bClipSpecular)
    {
      clip->specular.byte.r = s1->specular.byte.r + ((t * (s1->specular.byte.r - s2->specular.byte.r)) >> iV_DIVSHIFT);
      clip->specular.byte.g = s1->specular.byte.g + ((t * (s1->specular.byte.g - s2->specular.byte.g)) >> iV_DIVSHIFT);
      clip->specular.byte.b = s1->specular.byte.b + ((t * (s1->specular.byte.b - s2->specular.byte.b)) >> iV_DIVSHIFT);
      clip->specular.byte.a = s1->specular.byte.a + ((t * (s1->specular.byte.a - s2->specular.byte.a)) >> iV_DIVSHIFT);
    }

    n = 2;
  }
  return n;
}

//*************************************************************************

static int _ytclip_edge2d(iVertex* s1, iVertex* s2, iVertex* clip)

{
  int dy;
  int32 t;

  int n = 1;

  if (s2->y >= s1->y)
  {
    if (s1->y < rendSurface.clip.top)
    {
      if (s2->y <= rendSurface.clip.top)
        return 0;

      dy = s2->y - s1->y;

      if (dy != 0)
        clip->x = s1->x + (s2->x - s1->x) * (rendSurface.clip.top - s1->y) / dy;
      else
        clip->x = s1->x;

      clip->y = rendSurface.clip.top;

      // clip uv
      t = ((clip->y - s1->y) << iV_DIVSHIFT) / dy;
      clip->u = s1->u + ((t * (s2->u - s1->u)) >> iV_DIVSHIFT);
      clip->v = s1->v + ((t * (s2->v - s1->v)) >> iV_DIVSHIFT);
      clip->g = s1->g + ((t * (s2->g - s1->g)) >> iV_DIVSHIFT);
      clip->z = s1->z + ((t * (s2->z - s1->z)) >> iV_DIVSHIFT);
    }
    else
      *clip = *s1;

    if (s2->y > rendSurface.clip.bottom)
    {
      if (s1->y > rendSurface.clip.bottom)
        return 0;

      clip++;

      dy = s2->y - s1->y;

      if (dy != 0)
        clip->x = s2->x - (s2->x - s1->x) * (s2->y - rendSurface.clip.bottom) / dy;
      else
        clip->x = s2->x;

      clip->y = rendSurface.clip.bottom;

      // clip uv
      t = ((clip->y - s1->y) << iV_DIVSHIFT) / dy;
      clip->u = s1->u + ((t * (s2->u - s1->u)) >> iV_DIVSHIFT);
      clip->v = s1->v + ((t * (s2->v - s1->v)) >> iV_DIVSHIFT);
      clip->g = s1->g + ((t * (s2->g - s1->g)) >> iV_DIVSHIFT);
      clip->z = s1->z + ((t * (s2->z - s1->z)) >> iV_DIVSHIFT);

      n = 2;
    }

    return n;
  }
  if (s1->y > rendSurface.clip.bottom)
  {
    if (s2->y >= rendSurface.clip.bottom)
      return 0;

    dy = s1->y - s2->y;

    if (dy != 0)
      clip->x = s1->x - (s1->x - s2->x) * (s1->y - rendSurface.clip.bottom) / dy;
    else
      clip->x = s1->x;

    clip->y = rendSurface.clip.bottom;

    // clip uv
    t = ((clip->y - s1->y) << iV_DIVSHIFT) / dy;
    clip->u = s1->u + ((t * (s1->u - s2->u)) >> iV_DIVSHIFT);
    clip->v = s1->v + ((t * (s1->v - s2->v)) >> iV_DIVSHIFT);
    clip->g = s1->g + ((t * (s1->g - s2->g)) >> iV_DIVSHIFT);
    clip->z = s1->z + ((t * (s1->z - s2->z)) >> iV_DIVSHIFT);
  }
  else
    *clip = *s1;

  if (s2->y < rendSurface.clip.top)
  {
    if (s1->y < rendSurface.clip.top)
      return 0;

    clip++;

    dy = s1->y - s2->y;

    if (dy != 0)
      clip->x = s2->x + (s1->x - s2->x) * (rendSurface.clip.top - s2->y) / dy;
    else
      clip->x = s2->x;

    clip->y = rendSurface.clip.top;

    // clip uv
    t = ((clip->y - s1->y) << iV_DIVSHIFT) / dy;
    clip->u = s1->u + ((t * (s1->u - s2->u)) >> iV_DIVSHIFT);
    clip->v = s1->v + ((t * (s1->v - s2->v)) >> iV_DIVSHIFT);
    clip->g = s1->g + ((t * (s1->g - s2->g)) >> iV_DIVSHIFT);
    clip->z = s1->z + ((t * (s1->z - s2->z)) >> iV_DIVSHIFT);

    n = 2;
  }

  return n;
}

//*************************************************************************
// New version - clips rgb lighting values
static int pie_ClipYT(PIEVERTEX* s1, PIEVERTEX* s2, PIEVERTEX* clip)

{
  int dy;
  int32 t;

  int n = 1;

  if (s2->sy >= s1->sy)
  {
    if (s1->sy < rendSurface.clip.top)
    {
      if (s2->sy <= rendSurface.clip.top)
        return 0;

      dy = s2->sy - s1->sy;

      if (dy != 0)
        clip->sx = s1->sx + (s2->sx - s1->sx) * (rendSurface.clip.top - s1->sy) / dy;
      else
        clip->sx = s1->sx;

      clip->sy = rendSurface.clip.top;

      // clip uv
      t = ((clip->sy - s1->sy) << iV_DIVSHIFT) / dy;
      clip->tu = s1->tu + ((t * (s2->tu - s1->tu)) >> iV_DIVSHIFT);
      clip->tv = s1->tv + ((t * (s2->tv - s1->tv)) >> iV_DIVSHIFT);
      clip->sz = s1->sz + ((t * (s2->sz - s1->sz)) >> iV_DIVSHIFT);
      clip->light.byte.r = s1->light.byte.r + ((t * (s2->light.byte.r - s1->light.byte.r)) >> iV_DIVSHIFT);
      clip->light.byte.g = s1->light.byte.g + ((t * (s2->light.byte.g - s1->light.byte.g)) >> iV_DIVSHIFT);
      clip->light.byte.b = s1->light.byte.b + ((t * (s2->light.byte.b - s1->light.byte.b)) >> iV_DIVSHIFT);
      clip->light.byte.a = s1->light.byte.a + ((t * (s2->light.byte.a - s1->light.byte.a)) >> iV_DIVSHIFT);
      if (bClipSpecular)
      {
        clip->specular.byte.r = s1->specular.byte.r + ((t * (s2->specular.byte.r - s1->specular.byte.r)) >> iV_DIVSHIFT);
        clip->specular.byte.g = s1->specular.byte.g + ((t * (s2->specular.byte.g - s1->specular.byte.g)) >> iV_DIVSHIFT);
        clip->specular.byte.b = s1->specular.byte.b + ((t * (s2->specular.byte.b - s1->specular.byte.b)) >> iV_DIVSHIFT);
        clip->specular.byte.a = s1->specular.byte.a + ((t * (s2->specular.byte.a - s1->specular.byte.a)) >> iV_DIVSHIFT);
      }
    }
    else
      *clip = *s1;

    if (s2->sy > rendSurface.clip.bottom)
    {
      if (s1->sy > rendSurface.clip.bottom)
        return 0;

      clip++;

      dy = s2->sy - s1->sy;

      if (dy != 0)
        clip->sx = s2->sx - (s2->sx - s1->sx) * (s2->sy - rendSurface.clip.bottom) / dy;
      else
        clip->sx = s2->sx;

      clip->sy = rendSurface.clip.bottom;

      // clip uv
      t = ((clip->sy - s1->sy) << iV_DIVSHIFT) / dy;
      clip->tu = s1->tu + ((t * (s2->tu - s1->tu)) >> iV_DIVSHIFT);
      clip->tv = s1->tv + ((t * (s2->tv - s1->tv)) >> iV_DIVSHIFT);
      clip->sz = s1->sz + ((t * (s2->sz - s1->sz)) >> iV_DIVSHIFT);
      clip->light.byte.r = s1->light.byte.r + ((t * (s2->light.byte.r - s1->light.byte.r)) >> iV_DIVSHIFT);
      clip->light.byte.g = s1->light.byte.g + ((t * (s2->light.byte.g - s1->light.byte.g)) >> iV_DIVSHIFT);
      clip->light.byte.b = s1->light.byte.b + ((t * (s2->light.byte.b - s1->light.byte.b)) >> iV_DIVSHIFT);
      clip->light.byte.a = s1->light.byte.a + ((t * (s2->light.byte.a - s1->light.byte.a)) >> iV_DIVSHIFT);
      if (bClipSpecular)
      {
        clip->specular.byte.r = s1->specular.byte.r + ((t * (s2->specular.byte.r - s1->specular.byte.r)) >> iV_DIVSHIFT);
        clip->specular.byte.g = s1->specular.byte.g + ((t * (s2->specular.byte.g - s1->specular.byte.g)) >> iV_DIVSHIFT);
        clip->specular.byte.b = s1->specular.byte.b + ((t * (s2->specular.byte.b - s1->specular.byte.b)) >> iV_DIVSHIFT);
        clip->specular.byte.a = s1->specular.byte.a + ((t * (s2->specular.byte.a - s1->specular.byte.a)) >> iV_DIVSHIFT);
      }

      n = 2;
    }

    return n;
  }
  if (s1->sy > rendSurface.clip.bottom)
  {
    if (s2->sy >= rendSurface.clip.bottom)
      return 0;

    dy = s1->sy - s2->sy;

    if (dy != 0)
      clip->sx = s1->sx - (s1->sx - s2->sx) * (s1->sy - rendSurface.clip.bottom) / dy;
    else
      clip->sx = s1->sx;

    clip->sy = rendSurface.clip.bottom;

    // clip uv
    t = ((clip->sy - s1->sy) << iV_DIVSHIFT) / dy;
    clip->tu = s1->tu + ((t * (s1->tu - s2->tu)) >> iV_DIVSHIFT);
    clip->tv = s1->tv + ((t * (s1->tv - s2->tv)) >> iV_DIVSHIFT);
    clip->sz = s1->sz + ((t * (s1->sz - s2->sz)) >> iV_DIVSHIFT);
    clip->light.byte.r = s1->light.byte.r + ((t * (s1->light.byte.r - s2->light.byte.r)) >> iV_DIVSHIFT);
    clip->light.byte.g = s1->light.byte.g + ((t * (s1->light.byte.g - s2->light.byte.g)) >> iV_DIVSHIFT);
    clip->light.byte.b = s1->light.byte.b + ((t * (s1->light.byte.b - s2->light.byte.b)) >> iV_DIVSHIFT);
    clip->light.byte.a = s1->light.byte.a + ((t * (s1->light.byte.a - s2->light.byte.a)) >> iV_DIVSHIFT);
    if (bClipSpecular)
    {
      clip->specular.byte.r = s1->specular.byte.r + ((t * (s1->specular.byte.r - s2->specular.byte.r)) >> iV_DIVSHIFT);
      clip->specular.byte.g = s1->specular.byte.g + ((t * (s1->specular.byte.g - s2->specular.byte.g)) >> iV_DIVSHIFT);
      clip->specular.byte.b = s1->specular.byte.b + ((t * (s1->specular.byte.b - s2->specular.byte.b)) >> iV_DIVSHIFT);
      clip->specular.byte.a = s1->specular.byte.a + ((t * (s1->specular.byte.a - s2->specular.byte.a)) >> iV_DIVSHIFT);
    }
  }
  else
    *clip = *s1;

  if (s2->sy < rendSurface.clip.top)
  {
    if (s1->sy < rendSurface.clip.top)
      return 0;

    clip++;

    dy = s1->sy - s2->sy;

    if (dy != 0)
      clip->sx = s2->sx + (s1->sx - s2->sx) * (rendSurface.clip.top - s2->sy) / dy;
    else
      clip->sx = s2->sx;

    clip->sy = rendSurface.clip.top;

    // clip uv
    t = ((clip->sy - s1->sy) << iV_DIVSHIFT) / dy;
    clip->tu = s1->tu + ((t * (s1->tu - s2->tu)) >> iV_DIVSHIFT);
    clip->tv = s1->tv + ((t * (s1->tv - s2->tv)) >> iV_DIVSHIFT);
    clip->sz = s1->sz + ((t * (s1->sz - s2->sz)) >> iV_DIVSHIFT);
    clip->light.byte.r = s1->light.byte.r + ((t * (s1->light.byte.r - s2->light.byte.r)) >> iV_DIVSHIFT);
    clip->light.byte.g = s1->light.byte.g + ((t * (s1->light.byte.g - s2->light.byte.g)) >> iV_DIVSHIFT);
    clip->light.byte.b = s1->light.byte.b + ((t * (s1->light.byte.b - s2->light.byte.b)) >> iV_DIVSHIFT);
    clip->light.byte.a = s1->light.byte.a + ((t * (s1->light.byte.a - s2->light.byte.a)) >> iV_DIVSHIFT);
    if (bClipSpecular)
    {
      clip->specular.byte.r = s1->specular.byte.r + ((t * (s1->specular.byte.r - s2->specular.byte.r)) >> iV_DIVSHIFT);
      clip->specular.byte.g = s1->specular.byte.g + ((t * (s1->specular.byte.g - s2->specular.byte.g)) >> iV_DIVSHIFT);
      clip->specular.byte.b = s1->specular.byte.b + ((t * (s1->specular.byte.b - s2->specular.byte.b)) >> iV_DIVSHIFT);
      clip->specular.byte.a = s1->specular.byte.a + ((t * (s1->specular.byte.a - s2->specular.byte.a)) >> iV_DIVSHIFT);
    }

    n = 2;
  }

  return n;
}

static int _xclip_edge2d(iVertex* s1, iVertex* s2, iVertex* clip)

{
  int dx;

  int n = 1;

  if (s2->x >= s1->x)
  {
    if (s1->x < rendSurface.clip.left)
    {
      if (s2->x <= rendSurface.clip.left)
        return 0;

      dx = s2->x - s1->x;

      if (dx != 0)
        clip->y = s1->y + (s2->y - s1->y) * (rendSurface.clip.left - s1->x) / dx;
      else
        clip->y = s1->y;

      clip->x = rendSurface.clip.left;
    }
    else
      *clip = *s1;

    if (s2->x > rendSurface.clip.right)
    {
      if (s1->x > rendSurface.clip.right)
        return 0;

      clip++;

      dx = s2->x - s1->x;

      if (dx != 0)
        clip->y = s2->y - (s2->y - s1->y) * (s2->x - rendSurface.clip.right) / dx;
      else
        clip->y = s2->y;

      clip->x = rendSurface.clip.right;

      n = 2;
    }

    return n;
  }
  if (s1->x > rendSurface.clip.right)
  {
    if (s2->x >= rendSurface.clip.right)
      return 0;

    dx = s1->x - s2->x;

    if (dx != 0)
      clip->y = s1->y - (s1->y - s2->y) * (s1->x - rendSurface.clip.right) / dx;
    else
      clip->y = s1->y;

    clip->x = rendSurface.clip.right;
  }
  else
    *clip = *s1;

  if (s2->x < rendSurface.clip.left)
  {
    if (s1->x < rendSurface.clip.left)
      return 0;

    clip++;

    dx = s1->x - s2->x;

    if (dx != 0)
      clip->y = s2->y + (s1->y - s2->y) * (rendSurface.clip.left - s2->x) / dx;
    else
      clip->y = s2->y;

    clip->x = rendSurface.clip.left;

    n = 2;
  }
  return n;
}

//*************************************************************************

static int _yclip_edge2d(iVertex* s1, iVertex* s2, iVertex* clip)

{
  int dy;

  int n = 1;

  if (s2->y >= s1->y)
  {
    if (s1->y < rendSurface.clip.top)
    {
      if (s2->y <= rendSurface.clip.top)
        return 0;

      dy = s2->y - s1->y;

      if (dy != 0)
        clip->x = s1->x + (s2->x - s1->x) * (rendSurface.clip.top - s1->y) / dy;
      else
        clip->x = s1->x;

      clip->y = rendSurface.clip.top;
    }
    else
      *clip = *s1;

    if (s2->y > rendSurface.clip.bottom)
    {
      if (s1->y > rendSurface.clip.bottom)
        return 0;

      clip++;

      dy = s2->y - s1->y;

      if (dy != 0)
        clip->x = s2->x - (s2->x - s1->x) * (s2->y - rendSurface.clip.bottom) / dy;
      else
        clip->x = s2->x;

      clip->y = rendSurface.clip.bottom;

      n = 2;
    }

    return n;
  }
  if (s1->y > rendSurface.clip.bottom)
  {
    if (s2->y >= rendSurface.clip.bottom)
      return 0;

    dy = s1->y - s2->y;

    if (dy != 0)
      clip->x = s1->x - (s1->x - s2->x) * (s1->y - rendSurface.clip.bottom) / dy;
    else
      clip->x = s1->x;

    clip->y = rendSurface.clip.bottom;
  }
  else
    *clip = *s1;

  if (s2->y < rendSurface.clip.top)
  {
    if (s1->y < rendSurface.clip.top)
      return 0;

    clip++;

    dy = s1->y - s2->y;

    if (dy != 0)
      clip->x = s2->x + (s1->x - s2->x) * (rendSurface.clip.top - s2->y) / dy;
    else
      clip->x = s2->x;

    clip->y = rendSurface.clip.top;

    n = 2;
  }

  return n;
}

int pie_ClipFlat2dLine(int32_t x0, int32_t y0, int32_t x1, int32_t y1)
{
  if ((x0 > LONG_TEST) || (y0 > LONG_TEST))
    /* bomb out for out of range points */
    return (0);

  if ((x1 > LONG_TEST) || (y1 > LONG_TEST))
    /* bomb out for out of range points */
    return (0);

  //check x0
  if (x0 < rendSurface.clip.left)
  {
    if (x1 < rendSurface.clip.left)
      return (0);
    //relign left edge

    y0 = y0 + ((y1 - y0) * (rendSurface.clip.left - x0)) / (x1 - x0);
    x0 = rendSurface.clip.left;
  }
  else if (x0 > rendSurface.clip.right)
  {
    if (x1 > rendSurface.clip.right)
      return (0);
    //relign right edge
    y0 = y0 - ((y1 - y0) * (rendSurface.clip.right - x0)) / (x1 - x0);
    x0 = rendSurface.clip.right;
  }
  //check y0
  if (y0 < rendSurface.clip.top)
  {
    if (y1 < rendSurface.clip.top)
      return (0);
    //relign top

    x0 = x0 + ((x1 - x0) * (rendSurface.clip.top - y0)) / (y1 - y0);
    y0 = rendSurface.clip.top;
  }
  else if (y0 > rendSurface.clip.bottom)
  {
    if (y1 > rendSurface.clip.bottom)
      return (0);
    //relign bottom
    x0 = x0 - ((x1 - x0) * (rendSurface.clip.bottom - y0)) / (y1 - y0);
    y0 = rendSurface.clip.bottom;
  }
  //check x1 (v1 is on screen)
  if (x1 < rendSurface.clip.left)
  {
    //relign left edge
    y1 = y1 + ((y0 - y1) * (rendSurface.clip.left - x1)) / (x0 - x1);
    x1 = rendSurface.clip.left;
  }
  else if (x1 > rendSurface.clip.right)
  {
    //relign right edge
    y1 = y1 - ((y0 - y1) * (rendSurface.clip.right - x1)) / (x0 - x1);
    x1 = rendSurface.clip.right;
  }
  //check y1
  if (y1 < rendSurface.clip.top)
  {
    //relign top
    x1 = x1 + ((x0 - x1) * (rendSurface.clip.top - y1)) / (y0 - y1);
    y1 = rendSurface.clip.top;
  }
  else if (y1 > rendSurface.clip.bottom)
  {
    //relign bottom
    x1 = x1 - ((x0 - x1) * (rendSurface.clip.bottom - y1)) / (y0 - y1);
    y1 = rendSurface.clip.bottom;
  }
  return 2;
}
