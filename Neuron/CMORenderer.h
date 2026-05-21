#pragma once

/*
 * CMORenderer.h - native-DX12 rendering of CMO mesh assets.
 *
 * GpuModel::Create parses a .cmo file (see CMOModel.h) and uploads its
 * geometry into static GPU vertex/index buffers. Render records draw calls
 * into the current frame's command list, lit by one directional light, using
 * the shared world camera (GetWorldCamera) for the view-projection -- so a
 * CMO mesh shares the scene and the depth buffer with the terrain/PIE path.
 *
 * This version renders static, untextured meshes. Skinned animation and
 * material textures are layered on in later steps; a skinned .cmo currently
 * renders in its bind pose.
 *
 * The renderer's GPU pipeline is created lazily on first use. ShutdownRenderer
 * releases it; call it before Neuron::Graphics::Core shutdown when CMO meshes
 * have been drawn.
 */

#include "CMOModel.h"

#include <DirectXMath.h>

#include <memory>
#include <string>
#include <vector>

struct ID3D12GraphicsCommandList;

namespace CMO
{
  // A directional light plus a constant ambient term.
  struct Light
  {
    DirectX::XMFLOAT3 direction = {-0.3f, -1.0f, -0.2f}; // travels FROM the light
    DirectX::XMFLOAT3 color = {1.0f, 1.0f, 1.0f};
    DirectX::XMFLOAT3 ambient = {0.25f, 0.25f, 0.25f};
  };

  // Blend mode for a draw. Opaque is the default world path; Additive/Alpha
  // back the pie_ADDITIVE / pie_TRANSLUCENT legacy draw flags.
  enum class CmoBlend { Opaque, Additive, Alpha };

  // A CMO mesh with GPU-resident vertex/index buffers, ready to draw.
  class GpuModel
  {
  public:
    ~GpuModel();

    // Parse a .cmo file and upload its geometry. Returns nullptr if the file
    // is missing/malformed or the GPU resources cannot be created.
    static std::unique_ptr<GpuModel> Create(const std::wstring& path);

    // Record draw calls for this model into cmdList. `world` places the mesh;
    // the view-projection comes from GetWorldCamera(). The render target and
    // depth buffer must already be bound on the command list.
    //
    // Overloads taking a `palette` apply per-bone skin matrices (from
    // CMO::EvaluateClip) to skinned submeshes; pass an empty palette to draw
    // skinned meshes in their bind pose. Unskinned submeshes ignore the
    // palette.
    void Render(ID3D12GraphicsCommandList* cmdList, DirectX::FXMMATRIX world, const Light& light) const;
    void Render(ID3D12GraphicsCommandList* cmdList, DirectX::FXMMATRIX world) const;
    void Render(ID3D12GraphicsCommandList* cmdList, DirectX::FXMMATRIX world,
                const BonePalette& palette, const Light& light) const;
    void Render(ID3D12GraphicsCommandList* cmdList, DirectX::FXMMATRIX world,
                const BonePalette& palette) const;

    // Variant for callers (e.g. pie_Draw3DShape) whose existing matrix stack
    // already combines model and view into one matrix. Internally computes
    // world = modelView * inverse(camera View) so lighting math still sees a
    // world-space normal, then proceeds like the Render overloads above.
    void RenderModelView(ID3D12GraphicsCommandList* cmdList, DirectX::FXMMATRIX modelView) const;
    void RenderModelView(ID3D12GraphicsCommandList* cmdList, DirectX::FXMMATRIX modelView, const Light& light) const;

    // General (unskinned) draw with caller-supplied per-object `world`, camera
    // `viewProj`, blend mode and per-object `tint` (rgb*a). Backs the UI button
    // path and the pie_ADDITIVE / pie_TRANSLUCENT world draws. Blended draws
    // render unlit (texture * tint, like the legacy flat FX path) with no alpha
    // cutout; opaque draws are lit with the colour-key alpha test. Skinned
    // submeshes are skipped on this path.
    void RenderWithViewProj(ID3D12GraphicsCommandList* cmdList, DirectX::FXMMATRIX world,
                            DirectX::FXMMATRIX viewProj, const Light& light, CmoBlend blend,
                            DirectX::XMFLOAT4 tint = {1.0f, 1.0f, 1.0f, 1.0f}) const;

  private:
    GpuModel();

    struct Impl;
    std::unique_ptr<Impl> m_impl;
  };

  // Release the shared CMO GPU pipeline. Safe to call when it was never
  // initialised (no-op).
  void ShutdownRenderer();

  // Process-lifetime cache. GetOrLoadModel parses and uploads a .cmo on the
  // first call for a given path and returns a borrowed pointer on every
  // subsequent call for the same path; nullptr if the file is missing or
  // malformed. ClearModelCache releases every cached model -- call it before
  // the D3D device is torn down (i.e. before Graphics::Core::Shutdown).
  GpuModel* GetOrLoadModel(const std::wstring& path);
  void      ClearModelCache();
}
