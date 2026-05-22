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
