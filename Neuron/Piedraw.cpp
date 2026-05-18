#include "pch.h"
#include "DX12DrawLayer.h"
#include "imd.h"
#include "ivisdef.h"
#include "pieclip.h"
#include "piedef.h"
#include "piefunc.h"
#include "Transform.h"
#include "pieState.h"
#include "rendmode.h"
#include "Renderer.h"
#include "tex.h"

#include <vector>

#define MIST

/* D3DVAL macro for DX9 compatibility */
#define D3DVAL(x) ((float)(x))

static PIEPIXEL scrPoints[pie_MAX_POINTS];
static PIEVERTEX pieVrts[pie_MAX_POLY_VERTS];
static PIEVERTEX clippedVrts[pie_MAX_POLY_VERTS];
static iVertex imdVrts[pie_MAX_POLY_VERTS];
static int32_t pieCount = 0;
static int32_t tileCount = 0;
static int32_t polyCount = 0;

//pievertex draw poly (low level) //all modes from PIEVERTEX data
static void pie_PiePoly(PIEPOLY* poly, bool bClip);
static void pie_PiePolyFrame(PIEPOLY* poly, int32_t frame, bool bClip);

/*
 *	Source
 */

#ifdef BSPIMD
extern iIMDShape* BSPimd;	// global defined here for speed 
extern iIMDPoly* BSPScrVertices;
uint32_t ShapeTexPage;
uint32_t ShapeFrame;

// This is a BSP routine that draws a linked list of polygon
// .. Its in here becuase it uses in inline function "DrawPoly"

// BSP object position
static iVector BSPObject;
static iVector BSPCamera;
static int32_t BSPObject_Yaw = 0, BSPObject_Pitch = 0;

void SetBSPObjectPos(int32_t x, int32_t y, int32_t z)
{
  BSPObject.x = x;
  BSPObject.y = y;
  BSPObject.z = z;
  // Reset the yaw & pitch

  // these values must be set every time they are used ...
  BSPObject_Yaw = 0;
  BSPObject_Pitch = 0;
}

// This MUST be called after SetBSPObjectPos ...

void SetBSPObjectRot(int32_t Yaw, int32_t Pitch)
{
  BSPObject_Yaw = Yaw;
  BSPObject_Pitch = Pitch;
}

// This must be called once per frame after the terrainMidX & player.p values have been updated
void SetBSPCameraPos(int32_t x, int32_t y, int32_t z)
{
  BSPCamera.x = x;
  BSPCamera.y = y;
  BSPCamera.z = z;
}

#endif

void pie_Draw3DShape(iIMDShape* shape, int frame, int team, uint32_t col, uint32_t spec, int pieFlag, int pieFlagData)
{
  int32 tempY;

  int i, n;
  iVector* pVertices;
  PIEPIXEL* pPixels;
  iIMDPoly* pPolys;
  PIEPOLY piePoly;
  VERTEXID* index;
  PIELIGHT colour, specular;
  uint8_t alpha;

  pieCount++;

  // Fix for transparent buildings and features!! */
  if ((pieFlag & pie_TRANSLUCENT) && (pieFlagData > 220))
    pieFlag = pieFlagData = 0;	// force to bilinear and non-transparent
  // Fix for transparent buildings and features!! */

  // WARZONE light as byte passed in colour so expand
  if (col <= MAX_UB_LIGHT)
  {
      colour.byte.a = 255;//no fog
    colour.byte.r = static_cast<uint8_t>(col);
    colour.byte.g = static_cast<uint8_t>(col);
    colour.byte.b = static_cast<uint8_t>(col);
  }
  else
    colour.argb = col;
  specular.argb = spec;

  if (frame == 0)
    frame = team;

  // The pie_Translucent()/pie_Additive() capability gates that used to strip
  // these flags here were software-renderer legacy. Stripping them sent
  // smoke/explosion billboards down the opaque path, where the colour-keyed
  // FX atlas cell renders as a solid quad ("yellow box"). Hardware always
  // supports alpha and additive blending, so the flags are now honoured.

  // Keep fog state explicit per draw type: additive/translucent UI-style draws disable
  // hardware fog, while opaque world geometry re-enables it.
  /* Set tranlucency */
  if (pieFlag & pie_ADDITIVE)//Assume also translucent
  {
    pie_SetFogStatus(false);
    pie_SetBlendMode(BlendMode::Additive);
    alpha = 255 - specular.byte.a;
    alpha = pie_ByteScale(alpha, static_cast<uint8_t>(pieFlagData));//scale transparency by fog value
    colour.byte.a = alpha;
    colour.byte.r = pie_ByteScale(alpha, colour.byte.r);
    colour.byte.g = pie_ByteScale(alpha, colour.byte.g);
    colour.byte.b = pie_ByteScale(alpha, colour.byte.b);
    specular.argb = 0;
    pie_SetBilinear(true);
  }
  else if (pieFlag & pie_TRANSLUCENT)
  {
    pie_SetFogStatus(false);
    pie_SetBlendMode(BlendMode::Alpha);
    alpha = 255 - specular.byte.a;
    alpha = pie_ByteScale(alpha, static_cast<uint8_t>(pieFlagData));//scale transparency by fog value
    colour.byte.a = alpha;
    specular.argb = 0;
    pie_SetBilinear(false);//never bilinear with constant alpha, gives black edges 
  }
  else
  {
    if (pieFlag & pie_BUTTON)
    {
      pie_SetFogStatus(false);
      pie_SetDepthBufferStatus(DEPTH_CMP_LEQ_WRT_ON);
    }
    else
      pie_SetFogStatus(true);
    pie_SetBlendMode(BlendMode::Opaque);
    //if hardware fog then alpha is set else unused in decal mode
    //colour.byte.a = MAX_UB_LIGHT;
    if (pieFlag & pie_NO_BILINEAR)
      pie_SetBilinear(false);
    else
      pie_SetBilinear(true);
  }

  if (pieFlag & pie_RAISE)
    pieFlagData = (shape->ymax * (pie_RAISE_SCALE - pieFlagData)) / pie_RAISE_SCALE;

  pie_SetTexturePage(shape->m_texpage);

  // (DX12) Submit the shape to the GPU world path: model-space vertices and
  // the object's modelview matrix go to the vertex shader, which transforms,
  // projects and textures. Each polygon (a fan) is expanded to a triangle
  // list and the whole shape batched into one draw call.

  // Refresh the projection from the current geometric offset. World draws
  // share the terrain's offset; button renders move it per slot
  // (SetGeometricOffset), so this must track it per shape.
  DX12DrawLayer::SetWorldProjection(static_cast<float>(1 << rendSurface.xpshift),
                                    static_cast<float>(1 << rendSurface.ypshift),
                                    static_cast<float>(rendSurface.xcentre),
                                    static_cast<float>(rendSurface.ycentre),
                                    1.0f / 128000.0f);

  DX12DrawLayer::BlendMode blend = DX12DrawLayer::BlendMode::Opaque;
  if (pieFlag & pie_ADDITIVE)
    blend = DX12DrawLayer::BlendMode::Additive;
  else if (pieFlag & pie_TRANSLUCENT)
    blend = DX12DrawLayer::BlendMode::Alpha;

  // Additive shapes pre-multiply rgb by alpha in `colour`; the SrcAlpha,One
  // blend needs the texture alpha alone, so force the vertex alpha to 1.
  const uint32_t vertColour =
    (blend == DX12DrawLayer::BlendMode::Additive) ? (colour.argb | 0xFF000000u) : colour.argb;

  static std::vector<DX12DrawLayer::World3DVertex> worldTris;
  worldTris.clear();

  pPolys = shape->polys;
  for (i = 0; i < shape->npolys; i++, pPolys++)
  {
    const int np = pPolys->npnts;
    if (np < 3)
      continue;
    index = pPolys->pindex;
    DX12DrawLayer::World3DVertex pv[pie_MAX_POLY_VERTS];
    for (n = 0; n < np; n++)
    {
      const iVector& mv = shape->points[index[n]];
      int32_t vy = mv.y;
      if (pieFlag & pie_RAISE)
      {
        vy = mv.y - pieFlagData;
        if (vy < 0)
          vy = 0;
      }
      else if ((pieFlag & pie_HEIGHT_SCALED) && mv.y > 0)
        vy = (mv.y * pieFlagData) / pie_RAISE_SCALE;
      pv[n] = {static_cast<float>(mv.x), static_cast<float>(vy), static_cast<float>(mv.z),
               vertColour, static_cast<float>(pPolys->vrt[n].u), static_cast<float>(pPolys->vrt[n].v)};
    }
    // Triangulate the polygon fan into a triangle list.
    for (n = 1; n < np - 1; n++)
    {
      worldTris.push_back(pv[0]);
      worldTris.push_back(pv[n]);
      worldTris.push_back(pv[n + 1]);
    }
  }

  if (!worldTris.empty())
  {
    const XMFLOAT4X4& mv = Transform::GetMatrixF();
    DX12DrawLayer::DrawWorldGeometry(worldTris.data(), static_cast<int>(worldTris.size()),
                                    &mv._11, shape->m_texpage, blend);
  }

  if (pieFlag & pie_BUTTON)
    pie_SetDepthBufferStatus(DEPTH_CMP_ALWAYS_WRT_ON);
}

/***************************************************************************
 * pie_Drawimage
 *
 * General purpose blit function
 * Will support zbuffering, non_textured, coloured lighting and alpha effects
 *
 * replaces all ivis blit functions 
 *
 ***************************************************************************/
//d3d loses edge pixels in triangle draw
//this is a temporary correction that may become an option 

# define EDGE_CORRECTION 0

void pie_DrawImage(PIEIMAGE* image, PIERECT* dest, PIESTYLE* style)
{
  /* Set transparent color to be 0 red, 0 green, 0 blue, 0 alpha */
  polyCount++;

  // (DX12) Route 2D image blits through the DX12 draw layer.
  DX12DrawLayer::DrawImageRegion(image->texPage, image->tu, image->tv, image->tw, image->th,
                                 static_cast<float>(dest->x), static_cast<float>(dest->y),
                                 static_cast<float>(dest->x + dest->w),
                                 static_cast<float>(dest->y + dest->h),
                                 pie_GetColour(), DX12DrawLayer::BlendMode::Alpha);
}

/***************************************************************************
 * pie_Drawimage270
 *
 * General purpose blit function
 * Will support zbuffering, non_textured, coloured lighting and alpha effects
 *
 * replaces all ivis blit functions 
 *
 ***************************************************************************/

void pie_DrawImage270(PIEIMAGE* image, PIERECT* dest, PIESTYLE* style)
{
  /* Set transparent color to be 0 red, 0 green, 0 blue, 0 alpha */
  polyCount++;

  // (DX12) Drawn upright for now (matching the 270-rotated text path).
  DX12DrawLayer::DrawImageRegion(image->texPage, image->tu, image->tv, image->tw, image->th,
                                 static_cast<float>(dest->x), static_cast<float>(dest->y),
                                 static_cast<float>(dest->x + dest->h),
                                 static_cast<float>(dest->y + dest->w),
                                 pie_GetColour(), DX12DrawLayer::BlendMode::Alpha);
}

void pie_DrawLine(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t colour, bool bClip)
{
  polyCount++;

  pie_SetTexturePage(-1);

  if (bClip)
  {
    int32_t n = pie_ClipFlat2dLine(x0, y0, x1, y1);
    if (n != 2)
      return;
  }

  // TODO(dx12): reimplement the line draw
  // D3DDrawPoly(2, &d3dVrts[0]);
}

/***************************************************************************
 * pie_DrawRect
 *
 * universal rectangle function for hardware
 *
 * Assumes render mode set up externally, draws filled rectangle
 *
 ***************************************************************************/
# define D3D_RECT_CORRECTION 0

void pie_DrawRect(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t colour, bool bClip)
{
  int32_t swap;
  polyCount++;

  if (bClip)
  {
    if (x0 > rendSurface.clip.right || x1 < rendSurface.clip.left || y0 > rendSurface.clip.bottom || y1 < rendSurface.clip.top)
      return;

    if (x0 < rendSurface.clip.left)
      x0 = rendSurface.clip.left;
    if (x1 > rendSurface.clip.right)
      x1 = rendSurface.clip.right;
    if (y0 < rendSurface.clip.top)
      y0 = rendSurface.clip.top;
    if (y1 > rendSurface.clip.bottom)
      y1 = rendSurface.clip.bottom;
  }

  if (x1 < x0)
  {
    swap = x0;
    x0 = x1;
    x1 = swap;
  }
  if (y1 < y0)
  {
    swap = y0;
    y0 = y1;
    y1 = swap;
  }

  // TODO(dx12): reimplement the filled rectangle draw
}

/***************************************************************************
 * pie_PiePoly
 *
 * universal poly draw function for hardware
 *
 * Assumes render mode set up externally
 *
 ***************************************************************************/

static void pie_PiePoly(PIEPOLY* poly, bool bClip)
{
  static bool bBilinear;

  polyCount++;
  // handle texture animated polygons
  if (!(poly->flags & PIE_NO_CULL) && (poly->nVrts >= 3))
    //cull if backfaced
    if (!pie_PieClockwise(poly->pVrts))
      return;//culled

  if (bClip)
  {
    int32_t n = pie_ClipTextured(poly->nVrts, poly->pVrts, &clippedVrts[0],true);
    poly->nVrts = n;
    poly->pVrts = &clippedVrts[0];
  }
  if (poly->nVrts >= 3)
  {
    if (poly->flags & PIE_COLOURKEYED)
    {
      bBilinear = pie_GetBilinear();
      pie_SetBilinear(false);
      // TODO(dx12): reimplement the colour-keyed pie polygon draw
      pie_SetBilinear(bBilinear);
    }
    else
    {
      // TODO(dx12): reimplement the pie polygon draw
    }
  }
}

static void pie_PiePolyFrame(PIEPOLY* poly, int frame, bool bClip)
{
  int uFrame, vFrame, framesPerLine;

  // handle texture animated polygons
  if (!(poly->flags & PIE_NO_CULL) && (poly->nVrts >= 3))
  {
    //cull if backfaced
    if (!pie_PieClockwise(poly->pVrts))
      return;//culled
    poly->flags |= PIE_NO_CULL;//dont check culling again for this poly
  }

  if ((poly->flags & iV_IMD_TEXANIM) && (frame != 0))
  {
    if (poly->pTexAnim != nullptr)
    {
      if (poly->pTexAnim->nFrames >= 0)
        frame %= poly->pTexAnim->nFrames;
      else //frame is colour key
        frame %= (-poly->pTexAnim->nFrames);
      if (frame > 0)
      {
        const int32_t texPage = pie_GetTexturePage();
        const int32_t textureWidth = iV_TEXWIDTH(texPage);
        if (poly->pTexAnim->textureWidth > 0 && textureWidth > 0)
          framesPerLine = textureWidth / poly->pTexAnim->textureWidth;
        else
          framesPerLine = 1;
        if (framesPerLine < 1)
          framesPerLine = 1;

        vFrame = 0;
        while (frame >= framesPerLine)
        {
          frame -= framesPerLine;
          vFrame += poly->pTexAnim->textureHeight;
        }
        uFrame = frame * poly->pTexAnim->textureWidth;

        for (int j = 0; j < poly->nVrts; j++)
        {
          poly->pVrts[j].tu += uFrame;
          poly->pVrts[j].tv += vFrame;
        }
      }
    }
  }

  // Animated billboard-style polys that are drawn with translucent blending
  // need texture alpha, not binary colour-key rejection.
  if ((poly->flags & iV_IMD_TEXANIM) && (poly->flags & PIE_ALPHA))
    poly->flags &= ~PIE_COLOURKEYED;
#ifndef NO_RENDER
  //draw with new texture data
  pie_PiePoly(poly, bClip);
#endif
}

/***************************************************************************
 * pie_D3DPoly
 *
 * D3D specific poly draw function should change to use hardpoly
 *
 * Assumes render mode NOT set up externally
 *                     ---   
 ***************************************************************************/

void pie_D3DPoly(PIED3DPOLY* poly)
{
  polyCount++;
  // TODO(dx12): reimplement the D3D poly draw
}

//ivis style draw function
void pie_DrawTriangle(iVertex* pv, uint32_t renderFlags, iPoint* offset)
{
  iVertex clip[iV_POLY_MAX_POINTS];

  if (!pie_CLOCKWISE(pv[0].x, pv[0].y, pv[1].x, pv[1].y, pv[2].x, pv[2].y))
    return;

  uint32_t n = pie_PolyClipTex2D(3, pv, &clip[0]);
}

void pie_DrawPoly(int32_t numVrts, PIEVERTEX* aVrts, int32_t texPage, void* psEffects)
{
  /*	Since this is only used from within source for the terrain draw - we can backface cull the
    polygons.
    DX9: Backface culling is now handled by the D3D device cull mode
  */
#if 0
  if ((aVrts[1].sy - aVrts[0].sy) * (aVrts[2].sx - aVrts[1].sx) > (aVrts[1].sx - aVrts[0].sx) * (aVrts[2].sy - aVrts[1].sy))
    return;
#endif

  tileCount++;
  pie_SetTexturePage(texPage);
  pie_SetFogStatus(true);
  if (psEffects == nullptr)
    pie_SetBlendMode(BlendMode::Opaque);
  else
    pie_SetBlendMode(BlendMode::Alpha);
  pie_SetBilinear(true);

  /* Use software clipping to properly handle partially off-screen polygons */
  int32_t nClippedVrts = pie_ClipTextured(numVrts, &aVrts[0], &clippedVrts[0], true);

  /* Clipping may reduce polygon to less than 3 vertices (completely off-screen) */
  if (nClippedVrts < 3)
    return;

  // Apply per-effect alpha to the clipped vertices before the draw.
  if (psEffects != nullptr)
  {
    uint8_t* psAlpha = static_cast<uint8_t*>(psEffects);
    uint8_t alpha = *psAlpha;
    for (int32_t i = 0; i < nClippedVrts; i++)
      clippedVrts[i].light.byte.a = alpha;
  }
  // TODO(dx12): reimplement the terrain tile poly draw
}

void pie_GetResetCounts(int32_t* pPieCount, int32_t* pTileCount, int32_t* pPolyCount, int32_t* pStateCount)
{
  *pPieCount = pieCount;
  *pTileCount = tileCount;
  *pPolyCount = polyCount;
  *pStateCount = pieStateCount;

  pieCount = 0;
  tileCount = 0;
  polyCount = 0;
  pieStateCount = 0;
}
