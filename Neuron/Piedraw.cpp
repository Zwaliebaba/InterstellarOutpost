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


//ivis style draw function
void pie_DrawTriangle(iVertex* pv, uint32_t renderFlags, iPoint* offset)
{
  iVertex clip[iV_POLY_MAX_POINTS];

  if (!pie_CLOCKWISE(pv[0].x, pv[0].y, pv[1].x, pv[1].y, pv[2].x, pv[2].y))
    return;

  uint32_t n = pie_PolyClipTex2D(3, pv, &clip[0]);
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
