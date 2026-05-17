/*
 * DX12DrawLayer.cpp
 *
 * Phase 1 of the DirectX 9 -> DirectX 12 renderer migration.
 * See dx12-migration.md at the repository root.
 *
 * Immediate-mode 2D draw layer on Neuron::Graphics::Core: a root signature,
 * one pipeline state per blend mode, a per-frame dynamic vertex buffer and a
 * procedural texture. BeginFrame() / DrawQuad() submit screen-space quads.
 * The DDS file loader and a general texture manager are deferred to Phase 1d.
 */
#include "pch.h"
#include "DX12DrawLayer.h"
#include "GraphicsCore.h"
#include "GraphicsCommon.h"
#include "RootSignature.h"
#include "PipelineState.h"
#include "d3dx12.h"

#include <memory>
#include <vector>

// Shader bytecode, generated from Neuron/Shaders/*.hlsl by the FxCompile build
// step into Neuron/CompiledShaders/ (see dx12-migration.md, decision O2).
#include "CompiledShaders/UI_VS.h"
#include "CompiledShaders/UI_PS.h"

using namespace Neuron::Graphics;

namespace
{
  // Matches the UI_VS.hlsl input layout and TransformedVertex.
  struct UIVertex
  {
    float    x, y, z, rhw;
    uint32_t diffuse;  // ARGB8888
    uint32_t specular; // ARGB8888 (unused)
    float    u, v;
  };

  // Matches cbuffer UIConstants (register b0) in UI_VS.hlsl.
  struct UIConstants
  {
    float scaleX, scaleY, biasX, biasY;
  };

  const D3D12_INPUT_ELEMENT_DESC kInputLayout[] = {
    {"POSITION", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
    {"COLOR", 0, DXGI_FORMAT_B8G8R8A8_UNORM, 0, 16, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
    {"COLOR", 1, DXGI_FORMAT_B8G8R8A8_UNORM, 0, 20, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
    {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 24, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
  };

  constexpr UINT kTextureSize = 64;
  constexpr UINT kBlendModeCount = 3;
  constexpr UINT kMaxFrames = 3; // >= Core's back-buffer count
  constexpr UINT kVerticesPerFrame = 4096;
  constexpr UINT kVertexBufferBytes = kVerticesPerFrame * sizeof(UIVertex);
  constexpr UINT kConstantBufferBytes = 256;

  // Per-frame upload buffers, indexed by Core's back-buffer index. Core's
  // fence (MoveToNextFrame) guarantees a frame's buffers are no longer read
  // by the GPU before that frame index is reused.
  struct FrameBuffers
  {
    com_ptr<ID3D12Resource> vertexBuffer;
    uint8_t*                vertexData = nullptr;   // persistently mapped
    UINT                    vertexOffset = 0;       // bytes written this frame
    com_ptr<ID3D12Resource> constantBuffer;
    UIConstants*            constantData = nullptr; // persistently mapped
  };

  bool                           g_ready = false;
  // Root signature and pipeline states are heap-owned so Shutdown() can
  // release them before Core reports live objects (file-scope objects would
  // otherwise be destroyed only at process exit, after the report).
  std::unique_ptr<RootSignature> g_rootSig;
  std::unique_ptr<GraphicsPSO>   g_pso[kBlendModeCount];
  FrameBuffers                   g_frames[kMaxFrames];
  UINT                           g_currentFrame = 0;
  com_ptr<ID3D12Resource>        g_texture;
  DescriptorHandle               g_textureSrv;

  const wchar_t* BlendName(DX12DrawLayer::BlendMode mode)
  {
    switch (mode)
    {
    case DX12DrawLayer::BlendMode::Opaque:   return L"UI PSO Opaque";
    case DX12DrawLayer::BlendMode::Additive: return L"UI PSO Additive";
    default:                                 return L"UI PSO Alpha";
    }
  }

  const D3D12_BLEND_DESC& BlendDescFor(DX12DrawLayer::BlendMode mode)
  {
    switch (mode)
    {
    case DX12DrawLayer::BlendMode::Opaque:   return BlendDisable;
    case DX12DrawLayer::BlendMode::Additive: return BlendAdditive;
    default:                                 return BlendTraditional;
    }
  }

  void CreateRootSignature()
  {
    // b0: UI constants (vertex), t0: texture table (pixel), s0: static sampler.
    g_rootSig = std::make_unique<RootSignature>();
    g_rootSig->Reset(2, 1);
    (*g_rootSig)[0].InitAsConstantBuffer(0, D3D12_SHADER_VISIBILITY_VERTEX);
    (*g_rootSig)[1].InitAsDescriptorRange(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 0, 1, D3D12_SHADER_VISIBILITY_PIXEL);
    g_rootSig->InitStaticSampler(0, SamplerLinearWrapDesc, D3D12_SHADER_VISIBILITY_PIXEL);
    g_rootSig->Finalize(L"UI Root Signature", D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT);
  }

  void CreatePipelineStates()
  {
    const D3D12_INPUT_LAYOUT_DESC inputLayout = {kInputLayout, _countof(kInputLayout)};

    for (UINT i = 0; i < kBlendModeCount; ++i)
    {
      const auto mode = static_cast<DX12DrawLayer::BlendMode>(i);
      auto& pso = g_pso[i];
      pso = std::make_unique<GraphicsPSO>(BlendName(mode));
      pso->SetRootSignature(*g_rootSig);
      pso->SetVertexShader(g_UI_VS, sizeof(g_UI_VS));
      pso->SetPixelShader(g_UI_PS, sizeof(g_UI_PS));
      pso->SetInputLayout(&inputLayout);
      pso->SetBlendState(BlendDescFor(mode));
      pso->SetRasterizerState(RasterizerTwoSided); // 2D: no back-face culling
      pso->SetDepthStencilState(DepthStateDisabled);
      pso->SetSampleMask(UINT_MAX);
      pso->SetPrimitiveTopologyType(D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE);
      // Depth disabled -> the depth target format must be UNKNOWN.
      pso->SetRenderTargetFormat(Core::GetBackBufferFormat(), DXGI_FORMAT_UNKNOWN);
      pso->Finalize();
    }
  }

  void CreateFrameBuffers()
  {
    auto* device = Core::GetD3DDevice();
    const CD3DX12_HEAP_PROPERTIES uploadHeap(D3D12_HEAP_TYPE_UPLOAD);
    const CD3DX12_RANGE noRead(0, 0);

    for (FrameBuffers& fb : g_frames)
    {
      const CD3DX12_RESOURCE_DESC vbDesc = CD3DX12_RESOURCE_DESC::Buffer(kVertexBufferBytes);
      check_hresult(device->CreateCommittedResource(&uploadHeap, D3D12_HEAP_FLAG_NONE, &vbDesc,
                                                    D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
                                                    IID_PPV_ARGS(fb.vertexBuffer.put())));
      check_hresult(fb.vertexBuffer->Map(0, &noRead, reinterpret_cast<void**>(&fb.vertexData)));

      const CD3DX12_RESOURCE_DESC cbDesc = CD3DX12_RESOURCE_DESC::Buffer(kConstantBufferBytes);
      check_hresult(device->CreateCommittedResource(&uploadHeap, D3D12_HEAP_FLAG_NONE, &cbDesc,
                                                    D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
                                                    IID_PPV_ARGS(fb.constantBuffer.put())));
      check_hresult(fb.constantBuffer->Map(0, &noRead, reinterpret_cast<void**>(&fb.constantData)));
    }
  }

  void CreateTexture()
  {
    auto* device = Core::GetD3DDevice();
    const CD3DX12_HEAP_PROPERTIES uploadHeap(D3D12_HEAP_TYPE_UPLOAD);
    const CD3DX12_HEAP_PROPERTIES defaultHeap(D3D12_HEAP_TYPE_DEFAULT);
    const CD3DX12_RANGE noRead(0, 0);

    // Procedural 8x8-cell checkerboard (placeholder until the Phase 1d DDS
    // loader lands).
    std::vector<uint32_t> pixels(static_cast<size_t>(kTextureSize) * kTextureSize);
    for (UINT y = 0; y < kTextureSize; ++y)
      for (UINT x = 0; x < kTextureSize; ++x)
      {
        const bool light = (((x >> 3) ^ (y >> 3)) & 1u) != 0u;
        pixels[static_cast<size_t>(y) * kTextureSize + x] = light ? 0xFFFFFFFFu : 0xFF404040u;
      }

    const CD3DX12_RESOURCE_DESC texDesc =
      CD3DX12_RESOURCE_DESC::Tex2D(DXGI_FORMAT_R8G8B8A8_UNORM, kTextureSize, kTextureSize, 1, 1);
    check_hresult(device->CreateCommittedResource(&defaultHeap, D3D12_HEAP_FLAG_NONE, &texDesc,
                                                  D3D12_RESOURCE_STATE_COPY_DEST, nullptr,
                                                  IID_PPV_ARGS(g_texture.put())));

    D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint{};
    UINT64 uploadSize = 0;
    device->GetCopyableFootprints(&texDesc, 0, 1, 0, &footprint, nullptr, nullptr, &uploadSize);

    com_ptr<ID3D12Resource> texUpload;
    const CD3DX12_RESOURCE_DESC upDesc = CD3DX12_RESOURCE_DESC::Buffer(uploadSize);
    check_hresult(device->CreateCommittedResource(&uploadHeap, D3D12_HEAP_FLAG_NONE, &upDesc,
                                                  D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
                                                  IID_PPV_ARGS(texUpload.put())));

    uint8_t* dst = nullptr;
    check_hresult(texUpload->Map(0, &noRead, reinterpret_cast<void**>(&dst)));
    for (UINT y = 0; y < kTextureSize; ++y)
      memcpy(dst + footprint.Offset + static_cast<size_t>(y) * footprint.Footprint.RowPitch,
             pixels.data() + static_cast<size_t>(y) * kTextureSize, static_cast<size_t>(kTextureSize) * sizeof(uint32_t));
    texUpload->Unmap(0, nullptr);

    // Record the upload on Core's command list, execute it and wait so the
    // staging buffer can be released here.
    Core::ResetCommandAllocatorAndCommandlist();
    auto* commandList = Core::GetCommandList();

    const CD3DX12_TEXTURE_COPY_LOCATION dstLoc(g_texture.get(), 0u);
    const CD3DX12_TEXTURE_COPY_LOCATION srcLoc(texUpload.get(), footprint);
    commandList->CopyTextureRegion(&dstLoc, 0, 0, 0, &srcLoc, nullptr);

    const CD3DX12_RESOURCE_BARRIER toShaderResource = CD3DX12_RESOURCE_BARRIER::Transition(
      g_texture.get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    commandList->ResourceBarrier(1, &toShaderResource);

    Core::ExecuteCommandList(true);
    Core::WaitForGpu();

    // Shader resource view in a shader-visible heap (bound by Core::Prepare).
    g_textureSrv = Core::AllocateDescriptor(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
    srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    srvDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    srvDesc.Texture2D.MipLevels = 1;
    device->CreateShaderResourceView(g_texture.get(), &srvDesc, g_textureSrv);
  }
}

bool DX12DrawLayer::Initialize()
{
  if (g_ready)
    return true;
  if (!Core::GetD3DDevice())
    return false;

  CreateRootSignature();
  CreatePipelineStates();
  CreateFrameBuffers();
  CreateTexture();

  g_ready = true;
  return true;
}

void DX12DrawLayer::Shutdown()
{
  if (!g_ready)
    return;

  for (FrameBuffers& fb : g_frames)
  {
    if (fb.vertexBuffer && fb.vertexData)
      fb.vertexBuffer->Unmap(0, nullptr);
    if (fb.constantBuffer && fb.constantData)
      fb.constantBuffer->Unmap(0, nullptr);
    fb.vertexData = nullptr;
    fb.constantData = nullptr;
    fb.vertexBuffer = nullptr;
    fb.constantBuffer = nullptr;
  }
  g_texture = nullptr;

  // Release the pipeline states and root signature now, before
  // Core::Shutdown() reports live objects. The PSOs reference the root
  // signature, so release them first.
  for (auto& pso : g_pso)
    pso.reset();
  g_rootSig.reset();

  g_ready = false;
}

void DX12DrawLayer::BeginFrame()
{
  if (!g_ready)
    return;

  g_currentFrame = Core::GetCurrentFrameIndex();
  if (g_currentFrame >= kMaxFrames)
    g_currentFrame = 0;

  FrameBuffers& fb = g_frames[g_currentFrame];
  fb.vertexOffset = 0;

  // Refresh the pixel-to-clip transform from the current back-buffer size.
  const D3D12_VIEWPORT viewport = Core::GetScreenViewport();
  fb.constantData->scaleX = 2.0f / viewport.Width;
  fb.constantData->scaleY = -2.0f / viewport.Height;
  fb.constantData->biasX = -1.0f;
  fb.constantData->biasY = 1.0f;
}

void DX12DrawLayer::DrawQuad(float left, float top, float right, float bottom, uint32_t color, BlendMode blend)
{
  if (!g_ready)
    return;

  FrameBuffers& fb = g_frames[g_currentFrame];
  constexpr UINT kQuadBytes = 4 * sizeof(UIVertex);
  if (fb.vertexOffset + kQuadBytes > kVertexBufferBytes)
    return; // dynamic vertex buffer full for this frame

  const UIVertex verts[4] = {
    {left, top, 0.0f, 1.0f, color, 0u, 0.0f, 0.0f},
    {right, top, 0.0f, 1.0f, color, 0u, 1.0f, 0.0f},
    {left, bottom, 0.0f, 1.0f, color, 0u, 0.0f, 1.0f},
    {right, bottom, 0.0f, 1.0f, color, 0u, 1.0f, 1.0f},
  };
  memcpy(fb.vertexData + fb.vertexOffset, verts, kQuadBytes);

  D3D12_VERTEX_BUFFER_VIEW vbView;
  vbView.BufferLocation = fb.vertexBuffer->GetGPUVirtualAddress() + fb.vertexOffset;
  vbView.SizeInBytes = kQuadBytes;
  vbView.StrideInBytes = sizeof(UIVertex);
  fb.vertexOffset += kQuadBytes;

  auto* commandList = Core::GetCommandList();
  const D3D12_VIEWPORT viewport = Core::GetScreenViewport();
  const D3D12_RECT scissor = Core::GetScissorRect();

  commandList->SetGraphicsRootSignature(g_rootSig->GetSignature());
  commandList->SetPipelineState(g_pso[static_cast<UINT>(blend)]->GetPipelineStateObject());
  commandList->SetGraphicsRootConstantBufferView(0, fb.constantBuffer->GetGPUVirtualAddress());
  commandList->SetGraphicsRootDescriptorTable(1, g_textureSrv);
  commandList->RSSetViewports(1, &viewport);
  commandList->RSSetScissorRects(1, &scissor);
  commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
  commandList->IASetVertexBuffers(0, 1, &vbView);
  commandList->DrawInstanced(4, 1, 0, 0);
}
