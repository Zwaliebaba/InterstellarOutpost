/*
 * CMORenderer.cpp - native-DX12 rendering of CMO mesh assets.
 *
 * Builds static GPU vertex/index buffers from a parsed CMO::Model and draws
 * them with one directional light. The shared GPU pipeline (root signature,
 * PSO, per-frame constant ring) is created lazily on first use.
 */
#include "pch.h"
#include "CMORenderer.h"
#include "CMOModel.h"
#include "Camera.h"
#include "DX12DrawLayer.h"
#include "GraphicsCore.h"
#include "GraphicsCommon.h"
#include "RootSignature.h"
#include "PipelineState.h"
#include "d3dx12.h"

#pragma comment(lib, "d3d12.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "dxguid.lib")

// Shader bytecode, generated from Neuron/Shaders/*.hlsl by the FxCompile build
// step into Neuron/CompiledShaders/.
#include "CompiledShaders/CMO_VS.h"
#include "CompiledShaders/CMO_VS_Skinned.h"
#include "CompiledShaders/CMO_PS.h"

#include <cstring>
#include <memory>
#include <vector>

using namespace Neuron::Graphics;
using namespace DirectX;

namespace
{
  // Matches cbuffer CMOConstants (register b0) in CMO_VS.hlsl / CMO_PS.hlsl.
  struct CMOConstants
  {
    XMFLOAT4X4 world;
    XMFLOAT4X4 viewProj;
    XMFLOAT4   lightDir;    // xyz: normalized direction TO the light
    XMFLOAT4   lightColor;
    XMFLOAT4   ambient;
    XMFLOAT4   matDiffuse;
    XMFLOAT4   matAmbient;
    XMFLOAT4   matEmissive;
    XMFLOAT4   tint;        // per-object colour * alpha (FX fade/tint); white for lit world draws
    XMFLOAT4   renderFlags; // x: 1=unlit (skip lighting), y: 1=alpha-test (opaque colour-key cutout)
  };
  static_assert(sizeof(CMOConstants) == 256, "CMOConstants layout mismatch");

  // The subset of CMO::Vertex (52-byte stride) consumed by CMO_VS.
  const D3D12_INPUT_ELEMENT_DESC kCmoInputLayout[] = {
    {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
    {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
    {"COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 40, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
    {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 44, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
  };

  // Skinned variant: the static layout above on slot 0 plus the parallel
  // CMO::SkinningVertex (32-byte stride) on slot 1, supplying the per-vertex
  // bone indices and weights consumed by CMO_VS_Skinned.
  const D3D12_INPUT_ELEMENT_DESC kCmoSkinnedInputLayout[] = {
    {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
    {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
    {"COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 40, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
    {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 44, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
    {"BLENDINDICES", 0, DXGI_FORMAT_R32G32B32A32_UINT, 1, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
    {"BLENDWEIGHT", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, 16, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
  };

  constexpr UINT kMaxFrames = 3; // >= Core's back-buffer count
  constexpr UINT kConstantSlotBytes = 256;
  constexpr UINT kConstantsPerFrame = 512;
  constexpr UINT kConstantRingBytes = kConstantSlotBytes * kConstantsPerFrame;

  // Bone palette: one matrix per bone, capped to kMaxBones (must match
  // CMO_MAX_BONES in CMO_VS_Skinned.hlsl). Each slot is one palette upload.
  constexpr UINT kMaxBones = 96;
  constexpr UINT kPaletteSlotBytes = kMaxBones * 64;   // 6144 bytes, 256-aligned
  constexpr UINT kPalettesPerFrame = 64;
  constexpr UINT kPaletteRingBytes = kPaletteSlotBytes * kPalettesPerFrame;

  // One frame's constant ring: an upload buffer written by Render and read by
  // the GPU; reset when that frame index next comes round.
  struct FrameRing
  {
    com_ptr<ID3D12Resource> buffer;
    uint8_t*                data = nullptr;
    UINT                    offset = 0;
  };

  std::unique_ptr<RootSignature> g_rootSig;
  std::unique_ptr<GraphicsPSO>   g_pso;
  std::unique_ptr<GraphicsPSO>   g_psoAdditive; // pie_ADDITIVE world draws
  std::unique_ptr<GraphicsPSO>   g_psoAlpha;    // pie_TRANSLUCENT world draws
  FrameRing                      g_rings[kMaxFrames];
  std::unique_ptr<RootSignature> g_skinnedRootSig;
  std::unique_ptr<GraphicsPSO>   g_skinnedPso;
  FrameRing                      g_paletteRings[kMaxFrames];
  com_ptr<ID3D12CommandAllocator>    g_uploadAllocator;
  com_ptr<ID3D12GraphicsCommandList> g_uploadList;
  bool g_ready = false;
  UINT g_lastFrameIndex = 0xffffffffu;

  void CreateRootSignature()
  {
    // b0: per-object constants, used by both the vertex and pixel shader.
    // t0: diffuse texture, pixel-only.  s0: static linear-wrap sampler.
    g_rootSig = std::make_unique<RootSignature>();
    g_rootSig->Reset(2, 1);
    (*g_rootSig)[0].InitAsConstantBuffer(0);
    (*g_rootSig)[1].InitAsDescriptorRange(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 0, 1, D3D12_SHADER_VISIBILITY_PIXEL);
    g_rootSig->InitStaticSampler(0, SamplerLinearWrapDesc, D3D12_SHADER_VISIBILITY_PIXEL);
    g_rootSig->Finalize(L"CMO Root Signature", D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT);
  }

  void CreatePipelineState()
  {
    const D3D12_INPUT_LAYOUT_DESC inputLayout = {kCmoInputLayout, _countof(kCmoInputLayout)};

    g_pso = std::make_unique<GraphicsPSO>(L"CMO Opaque PSO");
    g_pso->SetRootSignature(*g_rootSig);
    g_pso->SetVertexShader(g_CMO_VS, sizeof(g_CMO_VS));
    g_pso->SetPixelShader(g_CMO_PS, sizeof(g_CMO_PS));
    g_pso->SetInputLayout(&inputLayout);
    g_pso->SetBlendState(BlendDisable);
    // Two-sided: CMO_PS flips the normal toward the viewer on back faces, so
    // lighting is correct without depending on the source triangle winding.
    g_pso->SetRasterizerState(RasterizerTwoSided);
    g_pso->SetDepthStencilState(DepthStateReadWrite);
    g_pso->SetSampleMask(UINT_MAX);
    g_pso->SetPrimitiveTopologyType(D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE);
    g_pso->SetRenderTargetFormat(Core::GetBackBufferFormat(), Core::GetDepthBufferFormat());
    g_pso->Finalize();

    // Blended variants for pie_ADDITIVE / pie_TRANSLUCENT draws. Same pipeline
    // as the opaque PSO but with a blend state and depth-write disabled (test
    // only) so transparent geometry doesn't occlude itself or what's behind.
    // BlendTraditionalAdditive (SrcAlpha, One) matches the legacy IMD additive
    // path: the SrcAlpha factor masks colour-keyed (alpha 0) texels, so no
    // shader-side premultiply is needed.
    g_psoAdditive = std::make_unique<GraphicsPSO>(L"CMO Additive PSO");
    *g_psoAdditive = *g_pso;
    g_psoAdditive->SetBlendState(BlendTraditionalAdditive);
    g_psoAdditive->SetDepthStencilState(DepthStateReadOnly);
    g_psoAdditive->Finalize();

    g_psoAlpha = std::make_unique<GraphicsPSO>(L"CMO Alpha PSO");
    *g_psoAlpha = *g_pso;
    g_psoAlpha->SetBlendState(BlendTraditional);
    g_psoAlpha->SetDepthStencilState(DepthStateReadOnly);
    g_psoAlpha->Finalize();
  }

  void CreateConstantRings()
  {
    auto* device = Core::GetD3DDevice();
    const CD3DX12_HEAP_PROPERTIES uploadHeap(D3D12_HEAP_TYPE_UPLOAD);
    const CD3DX12_RESOURCE_DESC desc = CD3DX12_RESOURCE_DESC::Buffer(kConstantRingBytes);
    const CD3DX12_RANGE noRead(0, 0);

    for (FrameRing& ring : g_rings)
    {
      check_hresult(device->CreateCommittedResource(&uploadHeap, D3D12_HEAP_FLAG_NONE, &desc,
                                                    D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
                                                    IID_PPV_ARGS(ring.buffer.put())));
      check_hresult(ring.buffer->Map(0, &noRead, reinterpret_cast<void**>(&ring.data)));
      ring.offset = 0;
    }
  }

  // Dedicated upload command allocator + list, used to copy geometry from
  // staging buffers into the default heap.
  void CreateUploadContext()
  {
    auto* device = Core::GetD3DDevice();
    check_hresult(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,
                                                 IID_PPV_ARGS(g_uploadAllocator.put())));
    check_hresult(device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, g_uploadAllocator.get(), nullptr,
                                            IID_PPV_ARGS(g_uploadList.put())));
    check_hresult(g_uploadList->Close());
  }

  void CreateSkinnedRootSignature()
  {
    // b0: per-object constants (same layout as the static path).
    // b1: bone palette, vertex-only.
    // t0: diffuse texture, pixel-only.  s0: static linear-wrap sampler.
    g_skinnedRootSig = std::make_unique<RootSignature>();
    g_skinnedRootSig->Reset(3, 1);
    (*g_skinnedRootSig)[0].InitAsConstantBuffer(0);
    (*g_skinnedRootSig)[1].InitAsConstantBuffer(1, D3D12_SHADER_VISIBILITY_VERTEX);
    (*g_skinnedRootSig)[2].InitAsDescriptorRange(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 0, 1, D3D12_SHADER_VISIBILITY_PIXEL);
    g_skinnedRootSig->InitStaticSampler(0, SamplerLinearWrapDesc, D3D12_SHADER_VISIBILITY_PIXEL);
    g_skinnedRootSig->Finalize(L"CMO Skinned Root Signature",
                               D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT);
  }

  void CreateSkinnedPipelineState()
  {
    const D3D12_INPUT_LAYOUT_DESC inputLayout = {kCmoSkinnedInputLayout, _countof(kCmoSkinnedInputLayout)};

    g_skinnedPso = std::make_unique<GraphicsPSO>(L"CMO Skinned Opaque PSO");
    g_skinnedPso->SetRootSignature(*g_skinnedRootSig);
    g_skinnedPso->SetVertexShader(g_CMO_VS_Skinned, sizeof(g_CMO_VS_Skinned));
    g_skinnedPso->SetPixelShader(g_CMO_PS, sizeof(g_CMO_PS));
    g_skinnedPso->SetInputLayout(&inputLayout);
    g_skinnedPso->SetBlendState(BlendDisable);
    g_skinnedPso->SetRasterizerState(RasterizerTwoSided);
    g_skinnedPso->SetDepthStencilState(DepthStateReadWrite);
    g_skinnedPso->SetSampleMask(UINT_MAX);
    g_skinnedPso->SetPrimitiveTopologyType(D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE);
    g_skinnedPso->SetRenderTargetFormat(Core::GetBackBufferFormat(), Core::GetDepthBufferFormat());
    g_skinnedPso->Finalize();
  }

  void CreatePaletteRings()
  {
    auto* device = Core::GetD3DDevice();
    const CD3DX12_HEAP_PROPERTIES uploadHeap(D3D12_HEAP_TYPE_UPLOAD);
    const CD3DX12_RESOURCE_DESC desc = CD3DX12_RESOURCE_DESC::Buffer(kPaletteRingBytes);
    const CD3DX12_RANGE noRead(0, 0);

    for (FrameRing& ring : g_paletteRings)
    {
      check_hresult(device->CreateCommittedResource(&uploadHeap, D3D12_HEAP_FLAG_NONE, &desc,
                                                    D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
                                                    IID_PPV_ARGS(ring.buffer.put())));
      check_hresult(ring.buffer->Map(0, &noRead, reinterpret_cast<void**>(&ring.data)));
      ring.offset = 0;
    }
  }

  bool EnsureInitialized()
  {
    if (g_ready)
      return true;
    if (!Core::GetD3DDevice())
      return false;

    CreateRootSignature();
    CreatePipelineState();
    CreateConstantRings();
    CreateSkinnedRootSignature();
    CreateSkinnedPipelineState();
    CreatePaletteRings();
    CreateUploadContext();

    g_ready = true;
    return true;
  }

  // Create a default-heap buffer and copy `bytes` of `data` into it via a
  // staging buffer, leaving it in `finalState`. Returns nullptr on failure.
  com_ptr<ID3D12Resource> UploadDefaultBuffer(const void* data, size_t bytes, D3D12_RESOURCE_STATES finalState)
  {
    if (data == nullptr || bytes == 0)
      return nullptr;

    auto* device = Core::GetD3DDevice();
    const CD3DX12_HEAP_PROPERTIES defaultHeap(D3D12_HEAP_TYPE_DEFAULT);
    const CD3DX12_HEAP_PROPERTIES uploadHeap(D3D12_HEAP_TYPE_UPLOAD);
    const CD3DX12_RESOURCE_DESC desc = CD3DX12_RESOURCE_DESC::Buffer(bytes);

    com_ptr<ID3D12Resource> dst;
    // Buffers are always created in COMMON regardless of the requested state
    // (D3D12 warning #1328 if you ask for COPY_DEST). The CopyBufferRegion
    // below implicitly promotes this COMMON buffer to COPY_DEST, so the
    // post-copy barrier to finalState is still valid.
    check_hresult(device->CreateCommittedResource(&defaultHeap, D3D12_HEAP_FLAG_NONE, &desc,
                                                  D3D12_RESOURCE_STATE_COMMON, nullptr,
                                                  IID_PPV_ARGS(dst.put())));
    com_ptr<ID3D12Resource> upload;
    check_hresult(device->CreateCommittedResource(&uploadHeap, D3D12_HEAP_FLAG_NONE, &desc,
                                                  D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
                                                  IID_PPV_ARGS(upload.put())));

    void* mapped = nullptr;
    const CD3DX12_RANGE noRead(0, 0);
    check_hresult(upload->Map(0, &noRead, &mapped));
    std::memcpy(mapped, data, bytes);
    upload->Unmap(0, nullptr);

    // Record the copy on the dedicated upload list, execute it on the shared
    // queue and wait so the staging buffer is safe to release.
    check_hresult(g_uploadAllocator->Reset());
    check_hresult(g_uploadList->Reset(g_uploadAllocator.get(), nullptr));
    g_uploadList->CopyBufferRegion(dst.get(), 0, upload.get(), 0, bytes);
    const CD3DX12_RESOURCE_BARRIER toFinal =
      CD3DX12_RESOURCE_BARRIER::Transition(dst.get(), D3D12_RESOURCE_STATE_COPY_DEST, finalState);
    g_uploadList->ResourceBarrier(1, &toFinal);
    check_hresult(g_uploadList->Close());
    ID3D12CommandList* lists[] = {g_uploadList.get()};
    Core::GetCommandQueue()->ExecuteCommandLists(1, lists);
    Core::WaitForGpu(); // upload buffer is safe to release after this

    return dst;
  }

  // Reset the ring for the current frame the first time it is seen this
  // frame; return that frame index.
  UINT AdvanceFrameIfNeeded()
  {
    UINT frame = Core::GetCurrentFrameIndex();
    if (frame >= kMaxFrames)
      frame = 0;
    if (frame != g_lastFrameIndex)
    {
      g_rings[frame].offset = 0;
      g_paletteRings[frame].offset = 0;
      g_lastFrameIndex = frame;
    }
    return frame;
  }

  // Append one constant block to the frame's ring. Returns the GPU address,
  // or 0 if the ring is exhausted this frame.
  D3D12_GPU_VIRTUAL_ADDRESS WriteConstants(UINT frame, const CMOConstants& cb)
  {
    FrameRing& ring = g_rings[frame];
    if (ring.offset + kConstantSlotBytes > kConstantRingBytes)
      return 0;
    std::memcpy(ring.data + ring.offset, &cb, sizeof(cb));
    const D3D12_GPU_VIRTUAL_ADDRESS addr = ring.buffer->GetGPUVirtualAddress() + ring.offset;
    ring.offset += kConstantSlotBytes;
    return addr;
  }

  // Append one bone palette upload to the frame's palette ring. `bones` is a
  // row-major XMFLOAT4X4 array of length `count` (clamped to kMaxBones); any
  // trailing slots up to kMaxBones are filled with identity. Returns the GPU
  // address, or 0 if the ring is exhausted this frame.
  D3D12_GPU_VIRTUAL_ADDRESS WritePalette(UINT frame, const DirectX::XMFLOAT4X4* bones, UINT count)
  {
    FrameRing& ring = g_paletteRings[frame];
    if (ring.offset + kPaletteSlotBytes > kPaletteRingBytes)
      return 0;

    uint8_t* dst = ring.data + ring.offset;
    const UINT used = (count < kMaxBones) ? count : kMaxBones;
    if (used > 0 && bones != nullptr)
      std::memcpy(dst, bones, static_cast<size_t>(used) * sizeof(DirectX::XMFLOAT4X4));
    if (used < kMaxBones)
    {
      DirectX::XMFLOAT4X4 identity;
      DirectX::XMStoreFloat4x4(&identity, DirectX::XMMatrixIdentity());
      DirectX::XMFLOAT4X4* slot = reinterpret_cast<DirectX::XMFLOAT4X4*>(dst) + used;
      for (UINT i = used; i < kMaxBones; ++i, ++slot)
        *slot = identity;
    }

    const D3D12_GPU_VIRTUAL_ADDRESS addr = ring.buffer->GetGPUVirtualAddress() + ring.offset;
    ring.offset += kPaletteSlotBytes;
    return addr;
  }
}

// One drawable submesh: a vertex/index buffer view plus its material colours.
struct CMO::GpuModel::Impl
{
  struct Draw
  {
    D3D12_VERTEX_BUFFER_VIEW vbv;
    D3D12_INDEX_BUFFER_VIEW  ibv;
    UINT                     indexCount;
    UINT                     startIndex;
    XMFLOAT4                 matDiffuse;
    XMFLOAT4                 matAmbient;
    XMFLOAT4                 matEmissive;
    D3D12_VERTEX_BUFFER_VIEW skinVbv;        // slot 1 for skinned draws; zeroed otherwise
    UINT                     boneCount;      // 0 for static draws
    int                      diffuseTexture; // shared-registry index; 0 = default white
  };

  std::vector<com_ptr<ID3D12Resource>> buffers; // keeps VB/IB resources alive
  std::vector<Draw>                    draws;
};

CMO::GpuModel::GpuModel() : m_impl(std::make_unique<Impl>()) {}
CMO::GpuModel::~GpuModel() = default;

std::unique_ptr<CMO::GpuModel> CMO::GpuModel::Create(const std::wstring& path)
{
  if (!EnsureInitialized())
  {
    Neuron::DebugTrace(L"CMO::GpuModel::Create: GPU pipeline not initialized for '{}'\n", path);
    return nullptr;
  }

  std::unique_ptr<Model> model = Model::Load(path);
  if (!model)
    return nullptr; // Model::Load already logged the specific reason

  auto gpu = std::unique_ptr<GpuModel>(new GpuModel());
  Impl& impl = *gpu->m_impl;

  for (const ModelMesh& mesh : model->Meshes())
  {
    // Upload this mesh's vertex buffers.
    std::vector<D3D12_VERTEX_BUFFER_VIEW> vbViews;
    vbViews.reserve(mesh.vertexBuffers.size());
    for (const std::vector<Vertex>& vb : mesh.vertexBuffers)
    {
      D3D12_VERTEX_BUFFER_VIEW view = {};
      if (!vb.empty())
      {
        const size_t bytes = vb.size() * sizeof(Vertex);
        com_ptr<ID3D12Resource> res =
          UploadDefaultBuffer(vb.data(), bytes, D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER);
        if (!res)
        {
          Neuron::DebugTrace(L"CMO::GpuModel::Create: vertex-buffer upload failed for '{}'\n", path);
          return nullptr;
        }
        view.BufferLocation = res->GetGPUVirtualAddress();
        view.SizeInBytes = static_cast<UINT>(bytes);
        view.StrideInBytes = sizeof(Vertex);
        impl.buffers.push_back(std::move(res));
      }
      vbViews.push_back(view);
    }

    // Upload this mesh's index buffers.
    std::vector<D3D12_INDEX_BUFFER_VIEW> ibViews;
    std::vector<UINT>                    ibCounts;
    ibViews.reserve(mesh.indexBuffers.size());
    ibCounts.reserve(mesh.indexBuffers.size());
    for (const std::vector<uint16_t>& ib : mesh.indexBuffers)
    {
      D3D12_INDEX_BUFFER_VIEW view = {};
      if (!ib.empty())
      {
        const size_t bytes = ib.size() * sizeof(uint16_t);
        com_ptr<ID3D12Resource> res = UploadDefaultBuffer(ib.data(), bytes, D3D12_RESOURCE_STATE_INDEX_BUFFER);
        if (!res)
          return nullptr;
        view.BufferLocation = res->GetGPUVirtualAddress();
        view.SizeInBytes = static_cast<UINT>(bytes);
        view.Format = DXGI_FORMAT_R16_UINT;
        impl.buffers.push_back(std::move(res));
      }
      ibViews.push_back(view);
      ibCounts.push_back(static_cast<UINT>(ib.size()));
    }

    // Upload this mesh's skinning vertex buffers (parallel to the vertex
    // buffers above). Empty for an unskinned mesh.
    std::vector<D3D12_VERTEX_BUFFER_VIEW> skinVbViews;
    skinVbViews.reserve(mesh.skinningBuffers.size());
    for (const std::vector<SkinningVertex>& sb : mesh.skinningBuffers)
    {
      D3D12_VERTEX_BUFFER_VIEW view = {};
      if (!sb.empty())
      {
        const size_t bytes = sb.size() * sizeof(SkinningVertex);
        com_ptr<ID3D12Resource> res =
          UploadDefaultBuffer(sb.data(), bytes, D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER);
        if (!res)
          return nullptr;
        view.BufferLocation = res->GetGPUVirtualAddress();
        view.SizeInBytes = static_cast<UINT>(bytes);
        view.StrideInBytes = sizeof(SkinningVertex);
        impl.buffers.push_back(std::move(res));
      }
      skinVbViews.push_back(view);
    }

    // One draw per submesh that references valid buffers.
    for (const SubMesh& sub : mesh.submeshes)
    {
      if (sub.vertexBufferIndex >= vbViews.size() || sub.indexBufferIndex >= ibViews.size())
        continue;
      const D3D12_VERTEX_BUFFER_VIEW& vbv = vbViews[sub.vertexBufferIndex];
      const D3D12_INDEX_BUFFER_VIEW& ibv = ibViews[sub.indexBufferIndex];
      if (vbv.SizeInBytes == 0 || ibv.SizeInBytes == 0 || sub.primCount == 0)
        continue;

      const uint64_t indexCount = static_cast<uint64_t>(sub.primCount) * 3;
      if (static_cast<uint64_t>(sub.startIndex) + indexCount > ibCounts[sub.indexBufferIndex])
        continue; // submesh index range runs past its index buffer

      Impl::Draw draw = {};
      draw.vbv = vbv;
      draw.ibv = ibv;
      draw.indexCount = static_cast<UINT>(indexCount);
      draw.startIndex = sub.startIndex;

      ModelMaterial mat; // sane defaults if the material index is out of range
      if (sub.materialIndex < mesh.materials.size())
        mat = mesh.materials[sub.materialIndex];
      draw.matDiffuse = mat.diffuse;
      draw.matAmbient = mat.ambient;
      draw.matEmissive = mat.emissive;

      // Resolve the diffuse texture through the shared registry. CMO
      // materials store a bare filename (e.g. "page-16-droid drives.dds");
      // the runtime layout puts texture pages under Assets\TexPages\, so we
      // prefix before handing the path to LoadTexture (which goes through
      // FileSys and prepends the Assets root). An empty name or a failed
      // load leaves diffuseTexture at the default white texture
      // (kDefaultTexture == 0), so the lit colour passes through.
      draw.diffuseTexture = DX12DrawLayer::kDefaultTexture;
      if (!mat.diffuseTexture.empty())
      {
        const std::wstring texPath = L"TexPages\\" + mat.diffuseTexture;
        const int loaded = DX12DrawLayer::LoadTexture(texPath);
        if (loaded >= 0)
          draw.diffuseTexture = loaded;
      }

      // Skinned mesh with a parallel skinning buffer: keep its VBV and bone
      // count so Render can switch to the skinned PSO.
      if (mesh.skinned && sub.vertexBufferIndex < skinVbViews.size() &&
          skinVbViews[sub.vertexBufferIndex].SizeInBytes > 0)
      {
        draw.skinVbv = skinVbViews[sub.vertexBufferIndex];
        draw.boneCount = static_cast<UINT>(mesh.bones.size());
      }

      impl.draws.push_back(draw);
    }
  }

  if (impl.draws.empty())
    return nullptr;

  return gpu;
}

void CMO::GpuModel::Render(ID3D12GraphicsCommandList* cmdList, FXMMATRIX world,
                           const BonePalette& palette, const Light& light) const
{
  if (cmdList == nullptr || !EnsureInitialized() || m_impl->draws.empty())
    return;

  const UINT frame = AdvanceFrameIfNeeded();

  // The shared world camera supplies the view-projection.
  const XMMATRIX viewProj = GetWorldCamera().ViewProjection();

  // CMO_PS wants the direction TO the light; Light::direction points away.
  XMFLOAT3 toLight;
  XMStoreFloat3(&toLight, XMVector3Normalize(XMVectorNegate(XMLoadFloat3(&light.direction))));

  CMOConstants cb{};
  XMStoreFloat4x4(&cb.world, world);
  XMStoreFloat4x4(&cb.viewProj, viewProj);
  cb.lightDir = XMFLOAT4(toLight.x, toLight.y, toLight.z, 0.0f);
  cb.lightColor = XMFLOAT4(light.color.x, light.color.y, light.color.z, 1.0f);
  cb.ambient = XMFLOAT4(light.ambient.x, light.ambient.y, light.ambient.z, 1.0f);
  cb.tint = XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f);   // lit opaque path
  cb.renderFlags = XMFLOAT4(0.0f, 1.0f, 0.0f, 0.0f);

  const D3D12_VIEWPORT viewport = Core::GetScreenViewport();
  const D3D12_RECT scissor = {0, 0, static_cast<LONG>(viewport.Width), static_cast<LONG>(viewport.Height)};
  cmdList->RSSetViewports(1, &viewport);
  cmdList->RSSetScissorRects(1, &scissor);
  cmdList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

  // An empty palette draws skinned meshes in the bind pose: WritePalette
  // fills identity for all kMaxBones entries when count is 0.
  const XMFLOAT4X4* paletteData = palette.empty() ? nullptr : palette.data();
  const UINT        paletteCount = static_cast<UINT>(palette.size());

  bool boundOnce = false;
  bool boundSkinned = false;

  for (const Impl::Draw& d : m_impl->draws)
  {
    const bool drawSkinned = d.boneCount > 0;

    // Switch root signature and PSO only when the skinned state changes.
    if (!boundOnce || drawSkinned != boundSkinned)
    {
      if (drawSkinned)
      {
        cmdList->SetGraphicsRootSignature(g_skinnedRootSig->GetSignature());
        cmdList->SetPipelineState(g_skinnedPso->GetPipelineStateObject());
      }
      else
      {
        cmdList->SetGraphicsRootSignature(g_rootSig->GetSignature());
        cmdList->SetPipelineState(g_pso->GetPipelineStateObject());
      }
      boundSkinned = drawSkinned;
      boundOnce = true;
    }

    cb.matDiffuse = d.matDiffuse;
    cb.matAmbient = d.matAmbient;
    cb.matEmissive = d.matEmissive;

    const D3D12_GPU_VIRTUAL_ADDRESS cbAddr = WriteConstants(frame, cb);
    if (cbAddr == 0)
      break; // constant ring exhausted this frame
    cmdList->SetGraphicsRootConstantBufferView(0, cbAddr);

    // Diffuse texture for this draw, resolved at Create. Static and skinned
    // root signatures put the SRV table at different parameter indices.
    const D3D12_GPU_DESCRIPTOR_HANDLE diffuseSrv = DX12DrawLayer::GetTextureSRV(d.diffuseTexture);

    if (drawSkinned)
    {
      const D3D12_GPU_VIRTUAL_ADDRESS palAddr = WritePalette(frame, paletteData, paletteCount);
      if (palAddr == 0)
        break; // palette ring exhausted this frame
      cmdList->SetGraphicsRootConstantBufferView(1, palAddr);
      cmdList->SetGraphicsRootDescriptorTable(2, diffuseSrv);

      const D3D12_VERTEX_BUFFER_VIEW streams[2] = {d.vbv, d.skinVbv};
      cmdList->IASetVertexBuffers(0, 2, streams);
    }
    else
    {
      cmdList->SetGraphicsRootDescriptorTable(1, diffuseSrv);
      cmdList->IASetVertexBuffers(0, 1, &d.vbv);
    }

    cmdList->IASetIndexBuffer(&d.ibv);
    cmdList->DrawIndexedInstanced(d.indexCount, 1, d.startIndex, 0, 0);
  }
}

void CMO::GpuModel::Render(ID3D12GraphicsCommandList* cmdList, FXMMATRIX world, const Light& light) const
{
  Render(cmdList, world, BonePalette{}, light);
}

void CMO::GpuModel::Render(ID3D12GraphicsCommandList* cmdList, FXMMATRIX world,
                           const BonePalette& palette) const
{
  Render(cmdList, world, palette, Light{});
}

void CMO::GpuModel::Render(ID3D12GraphicsCommandList* cmdList, FXMMATRIX world) const
{
  Render(cmdList, world, BonePalette{}, Light{});
}

void CMO::GpuModel::RenderModelView(ID3D12GraphicsCommandList* cmdList, FXMMATRIX modelView, const Light& light) const
{
  // The shared world camera carries View and Projection separately, so we
  // can peel View back off to recover the model-to-world matrix that the VS
  // expects. inverse(View) has no per-object component, so callers that draw
  // many objects per frame still pay the inverse only once per object (it's
  // a small cost compared to the Render path below).
  const XMMATRIX view = GetWorldCamera().View();
  const XMMATRIX invView = XMMatrixInverse(nullptr, view);
  const XMMATRIX world = XMMatrixMultiply(modelView, invView);
  Render(cmdList, world, light);
}

void CMO::GpuModel::RenderModelView(ID3D12GraphicsCommandList* cmdList, FXMMATRIX modelView) const
{
  RenderModelView(cmdList, modelView, Light{});
}

void CMO::GpuModel::RenderWithViewProj(ID3D12GraphicsCommandList* cmdList, FXMMATRIX world,
                                       FXMMATRIX viewProj, const Light& light, CmoBlend blend,
                                       XMFLOAT4 tint) const
{
  if (cmdList == nullptr || !EnsureInitialized() || m_impl->draws.empty())
    return;

  const UINT frame = AdvanceFrameIfNeeded();

  XMFLOAT3 toLight;
  XMStoreFloat3(&toLight, XMVector3Normalize(XMVectorNegate(XMLoadFloat3(&light.direction))));

  // Blended draws are the legacy flat FX path: unlit, no colour-key cutout
  // (the soft alpha edges are handled by the blend). Opaque draws are lit and
  // alpha-test the colour key.
  const bool unlit = blend != CmoBlend::Opaque;

  CMOConstants cb{};
  XMStoreFloat4x4(&cb.world, world);
  XMStoreFloat4x4(&cb.viewProj, viewProj);
  cb.lightDir = XMFLOAT4(toLight.x, toLight.y, toLight.z, 0.0f);
  cb.lightColor = XMFLOAT4(light.color.x, light.color.y, light.color.z, 1.0f);
  cb.ambient = XMFLOAT4(light.ambient.x, light.ambient.y, light.ambient.z, 1.0f);
  cb.tint = tint;
  cb.renderFlags = XMFLOAT4(unlit ? 1.0f : 0.0f, unlit ? 0.0f : 1.0f, 0.0f, 0.0f);

  const D3D12_VIEWPORT viewport = Core::GetScreenViewport();
  const D3D12_RECT scissor = {0, 0, static_cast<LONG>(viewport.Width), static_cast<LONG>(viewport.Height)};
  cmdList->RSSetViewports(1, &viewport);
  cmdList->RSSetScissorRects(1, &scissor);
  cmdList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

  GraphicsPSO* pso = g_pso.get();
  if (blend == CmoBlend::Additive)
    pso = g_psoAdditive.get();
  else if (blend == CmoBlend::Alpha)
    pso = g_psoAlpha.get();

  cmdList->SetGraphicsRootSignature(g_rootSig->GetSignature());
  cmdList->SetPipelineState(pso->GetPipelineStateObject());

  for (const Impl::Draw& d : m_impl->draws)
  {
    if (d.boneCount > 0)
      continue; // skinned meshes aren't drawn on the UI/blended path

    cb.matDiffuse = d.matDiffuse;
    cb.matAmbient = d.matAmbient;
    cb.matEmissive = d.matEmissive;

    const D3D12_GPU_VIRTUAL_ADDRESS cbAddr = WriteConstants(frame, cb);
    if (cbAddr == 0)
      break;
    cmdList->SetGraphicsRootConstantBufferView(0, cbAddr);

    const D3D12_GPU_DESCRIPTOR_HANDLE diffuseSrv = DX12DrawLayer::GetTextureSRV(d.diffuseTexture);
    cmdList->SetGraphicsRootDescriptorTable(1, diffuseSrv);
    cmdList->IASetVertexBuffers(0, 1, &d.vbv);
    cmdList->IASetIndexBuffer(&d.ibv);
    cmdList->DrawIndexedInstanced(d.indexCount, 1, d.startIndex, 0, 0);
  }
}

void CMO::ShutdownRenderer()
{
  if (!g_ready)
    return;

  for (FrameRing& ring : g_rings)
  {
    if (ring.buffer && ring.data)
      ring.buffer->Unmap(0, nullptr);
    ring.data = nullptr;
    ring.offset = 0;
    ring.buffer = nullptr;
  }
  for (FrameRing& ring : g_paletteRings)
  {
    if (ring.buffer && ring.data)
      ring.buffer->Unmap(0, nullptr);
    ring.data = nullptr;
    ring.offset = 0;
    ring.buffer = nullptr;
  }
  g_uploadList = nullptr;
  g_uploadAllocator = nullptr;
  g_skinnedPso.reset();
  g_skinnedRootSig.reset();
  g_psoAlpha.reset();
  g_psoAdditive.reset();
  g_pso.reset();
  g_rootSig.reset();
  g_lastFrameIndex = 0xffffffffu;
  g_ready = false;
}

namespace
{
  // Path -> GPU model, populated on demand by CMO::GetOrLoadModel. Failed
  // loads are stored as null entries so we do not retry parsing a missing or
  // malformed file every frame.
  std::unordered_map<std::wstring, std::unique_ptr<CMO::GpuModel>> g_modelCache;
}

CMO::GpuModel* CMO::GetOrLoadModel(const std::wstring& path)
{
  auto it = g_modelCache.find(path);
  if (it != g_modelCache.end())
    return it->second.get();

  auto model = CMO::GpuModel::Create(path);
  CMO::GpuModel* raw = model.get();
  if (raw == nullptr)
  {
    // First time we tried to load this path: emit an error. The null entry
    // we are about to insert means we won't log again for the same path.
    Neuron::DebugTrace(L"CMO::GetOrLoadModel: failed to load '{}'\n", path);
  }
  g_modelCache.emplace(path, std::move(model));
  return raw;
}

void CMO::ClearModelCache()
{
  g_modelCache.clear();
}
