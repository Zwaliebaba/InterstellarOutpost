/*
 * DX12DrawLayer.cpp
 *
 * Phase 1b of the DirectX 9 -> DirectX 12 renderer migration.
 * See dx12-migration.md at the repository root.
 *
 * Builds the minimal 2D draw pipeline on Neuron::Graphics::Core: a root
 * signature, the UI pipeline state (compiled from Neuron/Shaders/UI_*.hlsl),
 * a constant buffer, a vertex buffer and a procedural texture. DrawTexturedQuad
 * records one textured quad -- the Phase 1 checkpoint. The DDS file loader and
 * a general texture manager are deferred to Phase 1c.
 */
#include "pch.h"
#include "DX12DrawLayer.h"
#include "GraphicsCore.h"
#include "GraphicsCommon.h"
#include "RootSignature.h"
#include "PipelineState.h"
#include "d3dx12.h"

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

  bool                     g_ready = false;
  RootSignature            g_rootSig;
  GraphicsPSO              g_pso(L"UI PSO");
  com_ptr<ID3D12Resource>  g_vertexBuffer;
  D3D12_VERTEX_BUFFER_VIEW g_vbView{};
  com_ptr<ID3D12Resource>  g_constantBuffer;
  UIConstants*             g_constantData = nullptr; // persistently mapped
  com_ptr<ID3D12Resource>  g_texture;
  DescriptorHandle         g_textureSrv;

  void CreateRootSignatureAndPSO()
  {
    // b0: UI constants (vertex), t0: texture table (pixel), s0: static sampler.
    g_rootSig.Reset(2, 1);
    g_rootSig[0].InitAsConstantBuffer(0, D3D12_SHADER_VISIBILITY_VERTEX);
    g_rootSig[1].InitAsDescriptorRange(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 0, 1, D3D12_SHADER_VISIBILITY_PIXEL);
    g_rootSig.InitStaticSampler(0, SamplerLinearWrapDesc, D3D12_SHADER_VISIBILITY_PIXEL);
    g_rootSig.Finalize(L"UI Root Signature", D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT);

    const D3D12_INPUT_LAYOUT_DESC inputLayout = {kInputLayout, _countof(kInputLayout)};

    g_pso.SetRootSignature(g_rootSig);
    g_pso.SetVertexShader(g_UI_VS, sizeof(g_UI_VS));
    g_pso.SetPixelShader(g_UI_PS, sizeof(g_UI_PS));
    g_pso.SetInputLayout(&inputLayout);
    g_pso.SetBlendState(BlendTraditional);       // straight alpha blend
    g_pso.SetRasterizerState(RasterizerTwoSided); // 2D: no back-face culling
    g_pso.SetDepthStencilState(DepthStateDisabled);
    g_pso.SetSampleMask(UINT_MAX);
    g_pso.SetPrimitiveTopologyType(D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE);
    // Depth disabled -> the depth target format must be UNKNOWN.
    g_pso.SetRenderTargetFormat(Core::GetBackBufferFormat(), DXGI_FORMAT_UNKNOWN);
    g_pso.Finalize();
  }

  void CreateGeometryAndConstants()
  {
    auto* device = Core::GetD3DDevice();
    const CD3DX12_HEAP_PROPERTIES uploadHeap(D3D12_HEAP_TYPE_UPLOAD);
    const CD3DX12_RANGE noRead(0, 0);

    // A 500 x 360 quad, given in screen-pixel space, opaque white, UV 0..1.
    const UIVertex quad[4] = {
      {390.0f, 180.0f, 0.0f, 1.0f, 0xFFFFFFFFu, 0u, 0.0f, 0.0f}, // top-left
      {890.0f, 180.0f, 0.0f, 1.0f, 0xFFFFFFFFu, 0u, 1.0f, 0.0f}, // top-right
      {390.0f, 540.0f, 0.0f, 1.0f, 0xFFFFFFFFu, 0u, 0.0f, 1.0f}, // bottom-left
      {890.0f, 540.0f, 0.0f, 1.0f, 0xFFFFFFFFu, 0u, 1.0f, 1.0f}, // bottom-right
    };

    const CD3DX12_RESOURCE_DESC vbDesc = CD3DX12_RESOURCE_DESC::Buffer(sizeof(quad));
    check_hresult(device->CreateCommittedResource(&uploadHeap, D3D12_HEAP_FLAG_NONE, &vbDesc,
                                                  D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
                                                  IID_PPV_ARGS(g_vertexBuffer.put())));
    void* mapped = nullptr;
    check_hresult(g_vertexBuffer->Map(0, &noRead, &mapped));
    memcpy(mapped, quad, sizeof(quad));
    g_vertexBuffer->Unmap(0, nullptr);

    g_vbView.BufferLocation = g_vertexBuffer->GetGPUVirtualAddress();
    g_vbView.SizeInBytes = sizeof(quad);
    g_vbView.StrideInBytes = sizeof(UIVertex);

    // Constant buffer (256-byte aligned), left mapped and written each frame.
    const UINT cbSize = (sizeof(UIConstants) + 255u) & ~255u;
    const CD3DX12_RESOURCE_DESC cbDesc = CD3DX12_RESOURCE_DESC::Buffer(cbSize);
    check_hresult(device->CreateCommittedResource(&uploadHeap, D3D12_HEAP_FLAG_NONE, &cbDesc,
                                                  D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
                                                  IID_PPV_ARGS(g_constantBuffer.put())));
    check_hresult(g_constantBuffer->Map(0, &noRead, reinterpret_cast<void**>(&g_constantData)));
  }

  void CreateTexture()
  {
    auto* device = Core::GetD3DDevice();
    const CD3DX12_HEAP_PROPERTIES uploadHeap(D3D12_HEAP_TYPE_UPLOAD);
    const CD3DX12_HEAP_PROPERTIES defaultHeap(D3D12_HEAP_TYPE_DEFAULT);
    const CD3DX12_RANGE noRead(0, 0);

    // Procedural 8x8-cell checkerboard (placeholder until the Phase 1c DDS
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

  CreateRootSignatureAndPSO();
  CreateGeometryAndConstants();
  CreateTexture();

  g_ready = true;
  return true;
}

void DX12DrawLayer::Shutdown()
{
  if (!g_ready)
    return;

  if (g_constantBuffer && g_constantData)
  {
    g_constantBuffer->Unmap(0, nullptr);
    g_constantData = nullptr;
  }
  g_texture = nullptr;
  g_constantBuffer = nullptr;
  g_vertexBuffer = nullptr;
  g_ready = false;
}

void DX12DrawLayer::DrawTexturedQuad()
{
  if (!g_ready)
    return;

  auto* commandList = Core::GetCommandList();

  // Refresh the pixel-to-clip transform from the current back-buffer size.
  const D3D12_VIEWPORT viewport = Core::GetScreenViewport();
  g_constantData->scaleX = 2.0f / viewport.Width;
  g_constantData->scaleY = -2.0f / viewport.Height;
  g_constantData->biasX = -1.0f;
  g_constantData->biasY = 1.0f;

  commandList->SetGraphicsRootSignature(g_rootSig.GetSignature());
  commandList->SetPipelineState(g_pso.GetPipelineStateObject());
  commandList->SetGraphicsRootConstantBufferView(0, g_constantBuffer->GetGPUVirtualAddress());
  commandList->SetGraphicsRootDescriptorTable(1, g_textureSrv);

  const D3D12_RECT scissor = Core::GetScissorRect();
  commandList->RSSetViewports(1, &viewport);
  commandList->RSSetScissorRects(1, &scissor);

  commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
  commandList->IASetVertexBuffers(0, 1, &g_vbView);
  commandList->DrawInstanced(4, 1, 0, 0);
}
