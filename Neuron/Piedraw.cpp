#include "pch.h"
#include "Camera.h"
#include "CMORenderer.h"
#include "DX12DrawLayer.h"
#include "GraphicsCore.h"
#include "ivisdef.h"
#include "piedef.h"
#include "piefunc.h"
#include "Transform.h"
#include "pieState.h"
#include "rendmode.h"
#include "Renderer.h"

#include <vector>

#define MIST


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
  // CMO fast path: every PIE we loaded a matching .cmo for goes through the
  // native-DX12 renderer. The Transform stack already holds the caller's
  // model*view matrix; how it becomes the shader's world + view-projection
  // depends on the draw kind:
  //   - World draws: peel the camera view off the stack (so lighting sees a
  //     world-space normal) and project with the shared world camera.
  //   - Button draws (pie_BUTTON): the UI sets its own off-centre projection
  //     via the geometric offset, and the stack is the full model->view, so
  //     use the stack directly as world and that button projection.
  // pie_ADDITIVE / pie_TRANSLUCENT select the matching blend PSO and, for the
  // FX they back, an unlit tint reproducing the legacy per-object colour*alpha
  // (smoke/flash/glow fade). Opaque world draws keep the CMO directional
  // lighting (white tint). team/frame are still ignored.
  if (shape != nullptr && shape->pCmoModel != nullptr)
  {
    // Legacy "transparent building" guard: a translucent draw with a high fog
    // value collapses to opaque.
    if ((pieFlag & pie_TRANSLUCENT) && (pieFlagData > 220))
    {
      pieFlag = 0;
      pieFlagData = 0;
    }

    CMO::CmoBlend blend = CMO::CmoBlend::Opaque;
    if (pieFlag & pie_ADDITIVE)
      blend = CMO::CmoBlend::Additive;
    else if (pieFlag & pie_TRANSLUCENT)
      blend = CMO::CmoBlend::Alpha;

    // Per-object tint. Opaque world draws stay white (lit by the CMO light);
    // blended FX reproduce the legacy fixed-function colour/alpha so they fade
    // and tint as before.
    DirectX::XMFLOAT4 tint{1.0f, 1.0f, 1.0f, 1.0f};
    if (blend != CMO::CmoBlend::Opaque)
    {
      PIELIGHT colour, specular;
      if (col <= MAX_UB_LIGHT)
      {
        colour.byte.a = 255;
        colour.byte.r = colour.byte.g = colour.byte.b = static_cast<uint8_t>(col);
      }
      else
        colour.argb = col;
      specular.argb = spec;

      const uint8_t a = pie_ByteScale(static_cast<uint8_t>(255 - specular.byte.a),
                                      static_cast<uint8_t>(pieFlagData));
      if (blend == CMO::CmoBlend::Additive)
      {
        colour.byte.r = pie_ByteScale(a, colour.byte.r);
        colour.byte.g = pie_ByteScale(a, colour.byte.g);
        colour.byte.b = pie_ByteScale(a, colour.byte.b);
      }
      colour.byte.a = a;
      tint = {colour.byte.r / 255.0f, colour.byte.g / 255.0f,
              colour.byte.b / 255.0f, colour.byte.a / 255.0f};
    }

    const DirectX::XMMATRIX modelView = DirectX::XMLoadFloat4x4(&Transform::GetMatrixF());
    auto* cmdList = Neuron::Graphics::Core::GetCommandList();

    if (pieFlag & pie_BUTTON)
    {
      DX12DrawLayer::SetWorldProjection(static_cast<float>(1 << rendSurface.xpshift),
                                        static_cast<float>(1 << rendSurface.ypshift),
                                        static_cast<float>(rendSurface.xcentre),
                                        static_cast<float>(rendSurface.ycentre),
                                        128000.0f);
      DirectX::XMFLOAT4X4 projF;
      std::memcpy(&projF, DX12DrawLayer::GetWorldProjectionMatrix(), sizeof(projF));

      // Button previews are viewed head-on (the Transform stack has no camera
      // tilt), so the model's normals are effectively in the button's own
      // frame. The default overhead world light would leave the camera-facing
      // front dark; light from the camera direction (+Z, toward the model)
      // instead so -- with CMO_PS flipping normals toward the viewer -- the
      // visible front reads bright, close to the old flat-shaded button look.
      const CMO::Light buttonLight{{-0.2f, -0.3f, 0.9f}, {1.0f, 1.0f, 1.0f}, {0.45f, 0.45f, 0.45f}};
      shape->pCmoModel->RenderWithViewProj(cmdList, modelView, DirectX::XMLoadFloat4x4(&projF),
                                           buttonLight, blend, tint);
    }
    else
    {
      const DirectX::XMMATRIX view = GetWorldCamera().View();
      const DirectX::XMMATRIX world = DirectX::XMMatrixMultiply(modelView, DirectX::XMMatrixInverse(nullptr, view));
      shape->pCmoModel->RenderWithViewProj(cmdList, world, GetWorldCamera().ViewProjection(),
                                           CMO::Light{}, blend, tint);
    }
    return;
  }

  int i, n;
  iIMDPoly* pPolys;
  VERTEXID* index;
  PIELIGHT colour, specular;
  uint8_t alpha;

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
    Renderer::SetFogEnabled(false);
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
    Renderer::SetFogEnabled(false);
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
      Renderer::SetFogEnabled(false);
    }
    else
      Renderer::SetFogEnabled(pie_GetFogEnabled());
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
                                    128000.0f);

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
    const DirectX::XMFLOAT4X4& mv = Transform::GetMatrixF();
    DX12DrawLayer::DrawWorldGeometry(worldTris.data(), static_cast<int>(worldTris.size()),
                                    &mv._11, shape->m_texpage, blend);
  }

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
  // (DX12) Drawn upright for now (matching the 270-rotated text path).
  DX12DrawLayer::DrawImageRegion(image->texPage, image->tu, image->tv, image->tw, image->th,
                                 static_cast<float>(dest->x), static_cast<float>(dest->y),
                                 static_cast<float>(dest->x + dest->h),
                                 static_cast<float>(dest->y + dest->w),
                                 pie_GetColour(), DX12DrawLayer::BlendMode::Alpha);
}
