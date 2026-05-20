/*
 * DX12DrawLayer.cpp
 *
 * Phase 1 of the DirectX 9 -> DirectX 12 renderer migration.
 * See dx12-migration.md at the repository root.
 *
 * Immediate-mode 2D draw layer on Neuron::Graphics::Core: a root signature,
 * one pipeline state per blend mode, a per-frame dynamic vertex buffer and a
 * texture registry (a procedural default plus DDS files loaded on demand).
 * BeginFrame() / DrawQuad() submit screen-space quads.
 */
#include "pch.h"
#include "DX12DrawLayer.h"
#include "GraphicsCore.h"
#include "GraphicsCommon.h"
#include "RootSignature.h"
#include "PipelineState.h"
#include "LoaderHelpers.h" // DirectX::LoaderHelpers DDS parsing; pulls in DDS.h + FileSys.h
#include "d3dx12.h"

// GraphicsCore / d3dx12 pull in the DirectX 12 runtime; link its import
// libraries here (the project file does not list them otherwise).
#pragma comment(lib, "d3d12.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "dxguid.lib")

#include <cmath>
#include <memory>
#include <unordered_map>
#include <vector>

// Shader bytecode, generated from Neuron/Shaders/*.hlsl by the FxCompile build
// step into Neuron/CompiledShaders/ (see dx12-migration.md, decision O2).
#include "CompiledShaders/UI_VS.h"
#include "CompiledShaders/UI_PS.h"
#include "CompiledShaders/Terrain_VS.h"
#include "CompiledShaders/Terrain_PS.h"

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

  // Matches DX12DrawLayer::World3DVertex and the Terrain_VS.hlsl input layout.
  using World3DVertex = DX12DrawLayer::World3DVertex;

  // Matches cbuffer WorldConstants (register b0) in Terrain_VS.hlsl.
  struct WorldConstants
  {
    float modelView[16];   // row-major modelview
    float projection[16];  // row-major off-centre perspective (SetWorldProjection)
    float alphaRef;        // opaque draws clip texels below this alpha
    float pad0, pad1, pad2;
  };

  // A GPU texture plus its shader-visible SRV.
  struct Texture
  {
    com_ptr<ID3D12Resource> resource;
    DescriptorHandle        srv;
    uint32_t                width = 0;
    uint32_t                height = 0;
  };

  const D3D12_INPUT_ELEMENT_DESC kInputLayout[] = {
    {"POSITION", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
    {"COLOR", 0, DXGI_FORMAT_B8G8R8A8_UNORM, 0, 16, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
    {"COLOR", 1, DXGI_FORMAT_B8G8R8A8_UNORM, 0, 20, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
    {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 24, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
  };

  // Matches DX12DrawLayer::World3DVertex (Terrain_VS.hlsl input).
  const D3D12_INPUT_ELEMENT_DESC kWorldInputLayout[] = {
    {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
    {"COLOR", 0, DXGI_FORMAT_B8G8R8A8_UNORM, 0, 12, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
    {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 16, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
  };

  constexpr UINT kTextureSize = 64;
  constexpr UINT kBlendModeCount = 3;
  constexpr UINT kMaxFrames = 3; // >= Core's back-buffer count
  constexpr UINT kVerticesPerFrame = 4096;
  constexpr UINT kVertexBufferBytes = kVerticesPerFrame * sizeof(UIVertex);
  constexpr UINT kConstantBufferBytes = 256;
  constexpr int kMaxTexturePages = 256;

  // 3D world path: a larger per-frame vertex buffer (world geometry dwarfs the
  // UI) and a ring of 256-byte constant-buffer slots, one per world draw call.
  constexpr UINT kWorldVerticesPerFrame = 262144;
  constexpr UINT kWorldVertexBufferBytes = kWorldVerticesPerFrame * sizeof(World3DVertex);
  constexpr UINT kWorldConstantSlotBytes = 256;
  constexpr UINT kWorldConstantSlots = 4096;
  constexpr UINT kWorldConstantBufferBytes = kWorldConstantSlots * kWorldConstantSlotBytes;

  // World projection near plane. Matches the legacy cull (Transform::Project
  // rejects eye.z/4 below MIN_STRETCHED_Z, i.e. eye.z < 16), so it clips no
  // geometry the CPU path already kept. Adopt reverse-Z if distant z-fighting
  // appears under the hyperbolic depth.
  constexpr float kWorldNearZ = 16.0f;

  // Radar minimap: a dynamic texture re-uploaded each frame from a CPU buffer.
  // The staging row pitch is rounded to the D3D12 texture-copy alignment.
  constexpr UINT kRadarMaxSize = 128;
  constexpr UINT kRadarUploadRowPitch = ((kRadarMaxSize * 4) + 255) & ~255u;
  constexpr UINT kRadarUploadBytes = kRadarUploadRowPitch * kRadarMaxSize;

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

    // 3D world path.
    com_ptr<ID3D12Resource> worldVertexBuffer;
    uint8_t*                worldVertexData = nullptr;   // persistently mapped
    UINT                    worldVertexOffset = 0;       // bytes written this frame
    com_ptr<ID3D12Resource> worldConstantBuffer;
    uint8_t*                worldConstantData = nullptr; // persistently mapped
    UINT                    worldConstantOffset = 0;     // bytes written this frame

    // Radar staging upload (one per frame so the GPU copy never races the
    // next CPU write).
    com_ptr<ID3D12Resource> radarUpload;
    uint8_t*                radarUploadData = nullptr;   // persistently mapped
  };

  bool                           g_ready = false;
  // Root signature and pipeline states are heap-owned so Shutdown() can
  // release them before Core reports live objects (file-scope objects would
  // otherwise be destroyed only at process exit, after the report).
  std::unique_ptr<RootSignature> g_rootSig;
  std::unique_ptr<GraphicsPSO>   g_pso[kBlendModeCount];
  std::unique_ptr<GraphicsPSO>   g_pso3D[kBlendModeCount]; // depth-tested 3D world PSOs
  FrameBuffers                   g_frames[kMaxFrames];
  UINT                           g_currentFrame = 0;
  std::vector<Texture>           g_textures;       // index 0 == procedural default
  std::unordered_map<std::wstring, int> g_textureCache;
  int                            g_texturePages[kMaxTexturePages]; // page slot -> g_textures index, -1 if unset
  // A dedicated command allocator + list for one-off texture uploads, kept
  // separate from Core's per-frame command list (which is left open across
  // resource loading -- resetting its allocator for an upload would collide).
  com_ptr<ID3D12CommandAllocator>    g_uploadAllocator;
  com_ptr<ID3D12GraphicsCommandList> g_uploadList;

  // Per-frame world projection matrix (row-major; see SetWorldProjection).
  float g_worldProjection[16] = {1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f,
                                 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f};

  // Current 2D / world clip rectangle (screen pixels) used as the GPU scissor.
  // pie_Set2DClip feeds it; defaults to effectively unclipped.
  D3D12_RECT g_scissorRect = {0, 0, 16384, 16384};

  // Radar dynamic texture: registry index (-1 == not yet created) and the
  // resource state it was last left in.
  int                   g_radarTextureIndex = -1;
  D3D12_RESOURCE_STATES g_radarTextureState = D3D12_RESOURCE_STATE_COPY_DEST;

  // Translucent / additive world draws are deferred and replayed after every
  // opaque world draw of the frame, so they blend onto -- and depth-test
  // against -- the finished opaque scene (see FlushWorldTransparent).
  struct DeferredDraw
  {
    WorldConstants           cb;
    D3D12_RECT               scissor;     // scissor snapshot at submit time
    UINT                     vertOffset;  // index into g_deferredVerts
    int                      vertCount;
    int                      pageId;
    DX12DrawLayer::BlendMode blend;
  };
  std::vector<World3DVertex> g_deferredVerts;
  std::vector<DeferredDraw>  g_deferredDraws;

  const wchar_t* BlendName(DX12DrawLayer::BlendMode mode)
  {
    switch (mode)
    {
    case DX12DrawLayer::BlendMode::Opaque:   return L"UI PSO Opaque";
    case DX12DrawLayer::BlendMode::Additive: return L"UI PSO Additive";
    default:                                 return L"UI PSO Alpha";
    }
  }

  const wchar_t* World3DName(DX12DrawLayer::BlendMode mode)
  {
    switch (mode)
    {
    case DX12DrawLayer::BlendMode::Opaque:   return L"World PSO Opaque";
    case DX12DrawLayer::BlendMode::Additive: return L"World PSO Additive";
    default:                                 return L"World PSO Alpha";
    }
  }

  const D3D12_BLEND_DESC& BlendDescFor(DX12DrawLayer::BlendMode mode)
  {
    switch (mode)
    {
    case DX12DrawLayer::BlendMode::Opaque: return BlendDisable;
    // The DX9 TRANS_ADDITIVE mode is SrcAlpha,One -- the source-alpha weight
    // is what makes a non-black "transparent" texel (alpha 0) contribute
    // nothing. Plain One,One would add its raw colour as a halo.
    case DX12DrawLayer::BlendMode::Additive: return BlendTraditionalAdditive;
    default:                                 return BlendTraditional;
    }
  }

  // Create the dedicated upload command allocator + list.
  void CreateUploadContext()
  {
    auto* device = Core::GetD3DDevice();
    check_hresult(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(g_uploadAllocator.put())));
    check_hresult(device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, g_uploadAllocator.get(), nullptr,
                                            IID_PPV_ARGS(g_uploadList.put())));
    check_hresult(g_uploadList->Close());
  }

  // Create a GPU texture in the default heap, upload its subresources via a
  // staging buffer and the dedicated upload command list, and create a
  // shader-visible SRV.
  Texture CreateGpuTexture(const D3D12_RESOURCE_DESC& desc, D3D12_SUBRESOURCE_DATA* subresources, UINT subresourceCount)
  {
    auto* device = Core::GetD3DDevice();
    const CD3DX12_HEAP_PROPERTIES defaultHeap(D3D12_HEAP_TYPE_DEFAULT);
    const CD3DX12_HEAP_PROPERTIES uploadHeap(D3D12_HEAP_TYPE_UPLOAD);

    Texture tex;
    check_hresult(device->CreateCommittedResource(&defaultHeap, D3D12_HEAP_FLAG_NONE, &desc,
                                                  D3D12_RESOURCE_STATE_COPY_DEST, nullptr,
                                                  IID_PPV_ARGS(tex.resource.put())));

    const UINT64 uploadBytes = GetRequiredIntermediateSize(tex.resource.get(), 0, subresourceCount);
    const CD3DX12_RESOURCE_DESC uploadDesc = CD3DX12_RESOURCE_DESC::Buffer(uploadBytes);
    com_ptr<ID3D12Resource> uploadBuffer;
    check_hresult(device->CreateCommittedResource(&uploadHeap, D3D12_HEAP_FLAG_NONE, &uploadDesc,
                                                  D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
                                                  IID_PPV_ARGS(uploadBuffer.put())));

    // Record the upload on the dedicated upload list (not Core's per-frame
    // list, which may be mid-recording), execute it on the shared queue and
    // wait so the staging buffer is safe to release.
    check_hresult(g_uploadAllocator->Reset());
    check_hresult(g_uploadList->Reset(g_uploadAllocator.get(), nullptr));
    UpdateSubresources(g_uploadList.get(), tex.resource.get(), uploadBuffer.get(), 0, 0, subresourceCount, subresources);
    const CD3DX12_RESOURCE_BARRIER toShaderResource = CD3DX12_RESOURCE_BARRIER::Transition(
      tex.resource.get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    g_uploadList->ResourceBarrier(1, &toShaderResource);
    check_hresult(g_uploadList->Close());
    ID3D12CommandList* lists[] = {g_uploadList.get()};
    Core::GetCommandQueue()->ExecuteCommandLists(1, lists);
    Core::WaitForGpu(); // upload buffer is safe to release after this

    tex.srv = Core::AllocateDescriptor(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
    srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    srvDesc.Format = desc.Format;
    srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    srvDesc.Texture2D.MipLevels = desc.MipLevels;
    device->CreateShaderResourceView(tex.resource.get(), &srvDesc, tex.srv);

    tex.width = static_cast<uint32_t>(desc.Width);
    tex.height = desc.Height;
    return tex;
  }

  // Texture registry index 0: a solid-white texture. Untextured primitives
  // (lines, filled boxes, plain quads) sample it so the vertex colour passes
  // through unmodified; it is also the fallback for an out-of-range index.
  void CreateDefaultTexture()
  {
    std::vector<uint32_t> pixels(static_cast<size_t>(kTextureSize) * kTextureSize, 0xFFFFFFFFu);

    const CD3DX12_RESOURCE_DESC desc =
      CD3DX12_RESOURCE_DESC::Tex2D(DXGI_FORMAT_R8G8B8A8_UNORM, kTextureSize, kTextureSize, 1, 1);
    D3D12_SUBRESOURCE_DATA sub = {};
    sub.pData = pixels.data();
    sub.RowPitch = static_cast<LONG_PTR>(kTextureSize) * 4;
    sub.SlicePitch = sub.RowPitch * kTextureSize;

    g_textures.push_back(CreateGpuTexture(desc, &sub, 1));
  }

  // Create an empty GPU texture for the radar minimap, left in COPY_DEST so
  // UpdateRadarTexture can copy fresh pixels into it each frame.
  Texture CreateRadarTexture(uint32_t width, uint32_t height)
  {
    auto* device = Core::GetD3DDevice();
    const CD3DX12_HEAP_PROPERTIES defaultHeap(D3D12_HEAP_TYPE_DEFAULT);
    const CD3DX12_RESOURCE_DESC desc =
      CD3DX12_RESOURCE_DESC::Tex2D(DXGI_FORMAT_B8G8R8A8_UNORM, width, height, 1, 1);

    Texture tex;
    check_hresult(device->CreateCommittedResource(&defaultHeap, D3D12_HEAP_FLAG_NONE, &desc,
                                                  D3D12_RESOURCE_STATE_COPY_DEST, nullptr,
                                                  IID_PPV_ARGS(tex.resource.put())));

    tex.srv = Core::AllocateDescriptor(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
    srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    srvDesc.Format = desc.Format;
    srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    srvDesc.Texture2D.MipLevels = 1;
    device->CreateShaderResourceView(tex.resource.get(), &srvDesc, tex.srv);

    tex.width = width;
    tex.height = height;
    return tex;
  }

  // Parse a legacy-header DDS image in memory (BC-compressed or uncompressed,
  // with mip chain) into a GPU texture. DX10-extended-header DDS is not
  // supported.
  bool LoadDDSFromBuffer(const Neuron::byte_buffer_t& ddsData, Texture& out)
  {
    try
    {
      if (ddsData.empty())
        return false;

      const DirectX::DDS_HEADER* header = nullptr;
      const uint8_t* bitData = nullptr;
      size_t bitSize = 0;
      if (FAILED(DirectX::LoaderHelpers::LoadTextureDataFromMemory(ddsData, &header, &bitData, &bitSize)))
        return false;

      const DXGI_FORMAT format = DirectX::LoaderHelpers::GetDXGIFormat(header->ddspf);
      if (format == DXGI_FORMAT_UNKNOWN)
        return false;

      const uint32_t width = header->width;
      const uint32_t height = header->height;
      const uint32_t declaredMips = header->mipMapCount ? header->mipMapCount : 1;

      // Slice the DDS bit data into one subresource per mip level.
      std::vector<D3D12_SUBRESOURCE_DATA> subresources;
      const uint8_t* src = bitData;
      const uint8_t* const srcEnd = bitData + bitSize;
      uint32_t w = width;
      uint32_t h = height;
      for (uint32_t mip = 0; mip < declaredMips; ++mip)
      {
        size_t numBytes = 0;
        size_t rowBytes = 0;
        size_t numRows = 0;
        DirectX::LoaderHelpers::GetSurfaceInfo(w, h, format, &numBytes, &rowBytes, &numRows);
        if (numBytes == 0 || src + numBytes > srcEnd)
          break; // truncated, or fewer mips present than declared

        D3D12_SUBRESOURCE_DATA sub = {};
        sub.pData = src;
        sub.RowPitch = static_cast<LONG_PTR>(rowBytes);
        sub.SlicePitch = static_cast<LONG_PTR>(numBytes);
        subresources.push_back(sub);

        src += numBytes;
        w = w > 1 ? w >> 1 : 1;
        h = h > 1 ? h >> 1 : 1;
      }
      if (subresources.empty())
        return false;

      const CD3DX12_RESOURCE_DESC desc =
        CD3DX12_RESOURCE_DESC::Tex2D(format, width, height, 1, static_cast<UINT16>(subresources.size()));
      out = CreateGpuTexture(desc, subresources.data(), static_cast<UINT>(subresources.size()));
      return true;
    }
    catch (...)
    {
      return false; // a texture load failure must not abort the program
    }
  }

  // Load a DDS file from disk into a GPU texture.
  bool LoadDDSFile(const std::wstring& path, Texture& out)
  {
    return LoadDDSFromBuffer(Neuron::BinaryFile::ReadFile(path), out);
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

  // Depth-tested 3D world PSOs (one per blend mode), reusing the UI root
  // signature. The render-target description includes the depth-buffer format
  // so depth testing works; the 2D UI PSOs leave it UNKNOWN.
  void CreateWorldPipelineStates()
  {
    const D3D12_INPUT_LAYOUT_DESC inputLayout = {kWorldInputLayout, _countof(kWorldInputLayout)};

    for (UINT i = 0; i < kBlendModeCount; ++i)
    {
      const auto mode = static_cast<DX12DrawLayer::BlendMode>(i);
      auto& pso = g_pso3D[i];
      pso = std::make_unique<GraphicsPSO>(World3DName(mode));
      pso->SetRootSignature(*g_rootSig);
      pso->SetVertexShader(g_Terrain_VS, sizeof(g_Terrain_VS));
      pso->SetPixelShader(g_Terrain_PS, sizeof(g_Terrain_PS));
      pso->SetInputLayout(&inputLayout);
      pso->SetBlendState(BlendDescFor(mode));
      pso->SetRasterizerState(RasterizerTwoSided); // the pie_* path culls on the CPU
      // Opaque world geometry writes depth; translucent / additive draws
      // depth-test but must not write -- otherwise a transparent quad (e.g. an
      // additive landing light) punches a hole in the depth buffer and the
      // terrain behind it fails the test, leaving a dark box.
      pso->SetDepthStencilState(mode == DX12DrawLayer::BlendMode::Opaque ? DepthStateReadWrite
                                                                        : DepthStateReadOnly);
      pso->SetSampleMask(UINT_MAX);
      pso->SetPrimitiveTopologyType(D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE);
      pso->SetRenderTargetFormat(Core::GetBackBufferFormat(), Core::GetDepthBufferFormat());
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

      const CD3DX12_RESOURCE_DESC wvbDesc = CD3DX12_RESOURCE_DESC::Buffer(kWorldVertexBufferBytes);
      check_hresult(device->CreateCommittedResource(&uploadHeap, D3D12_HEAP_FLAG_NONE, &wvbDesc,
                                                    D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
                                                    IID_PPV_ARGS(fb.worldVertexBuffer.put())));
      check_hresult(fb.worldVertexBuffer->Map(0, &noRead, reinterpret_cast<void**>(&fb.worldVertexData)));

      const CD3DX12_RESOURCE_DESC wcbDesc = CD3DX12_RESOURCE_DESC::Buffer(kWorldConstantBufferBytes);
      check_hresult(device->CreateCommittedResource(&uploadHeap, D3D12_HEAP_FLAG_NONE, &wcbDesc,
                                                    D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
                                                    IID_PPV_ARGS(fb.worldConstantBuffer.put())));
      check_hresult(fb.worldConstantBuffer->Map(0, &noRead, reinterpret_cast<void**>(&fb.worldConstantData)));

      const CD3DX12_RESOURCE_DESC radarDesc = CD3DX12_RESOURCE_DESC::Buffer(kRadarUploadBytes);
      check_hresult(device->CreateCommittedResource(&uploadHeap, D3D12_HEAP_FLAG_NONE, &radarDesc,
                                                    D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
                                                    IID_PPV_ARGS(fb.radarUpload.put())));
      check_hresult(fb.radarUpload->Map(0, &noRead, reinterpret_cast<void**>(&fb.radarUploadData)));
    }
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
  CreateWorldPipelineStates();
  CreateFrameBuffers();
  CreateUploadContext();
  CreateDefaultTexture();
  for (int& page : g_texturePages)
    page = -1;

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
    if (fb.worldVertexBuffer && fb.worldVertexData)
      fb.worldVertexBuffer->Unmap(0, nullptr);
    if (fb.worldConstantBuffer && fb.worldConstantData)
      fb.worldConstantBuffer->Unmap(0, nullptr);
    if (fb.radarUpload && fb.radarUploadData)
      fb.radarUpload->Unmap(0, nullptr);
    fb.vertexData = nullptr;
    fb.constantData = nullptr;
    fb.vertexBuffer = nullptr;
    fb.constantBuffer = nullptr;
    fb.worldVertexData = nullptr;
    fb.worldConstantData = nullptr;
    fb.worldVertexBuffer = nullptr;
    fb.worldConstantBuffer = nullptr;
    fb.radarUploadData = nullptr;
    fb.radarUpload = nullptr;
  }
  g_textures.clear();
  g_textureCache.clear();
  g_radarTextureIndex = -1;
  g_radarTextureState = D3D12_RESOURCE_STATE_COPY_DEST;
  g_uploadList = nullptr;
  g_uploadAllocator = nullptr;

  // Release the pipeline states and root signature now, before
  // Core::Shutdown() reports live objects. The PSOs reference the root
  // signature, so release them first.
  for (auto& pso : g_pso)
    pso.reset();
  for (auto& pso : g_pso3D)
    pso.reset();
  g_rootSig.reset();

  g_ready = false;
}

int DX12DrawLayer::LoadTexture(const std::wstring& path)
{
  if (!g_ready)
    return -1;

  if (const auto it = g_textureCache.find(path); it != g_textureCache.end())
    return it->second;

  Texture texture;
  if (!LoadDDSFile(path, texture))
    return -1;

  const int index = static_cast<int>(g_textures.size());
  g_textures.push_back(std::move(texture));
  g_textureCache.emplace(path, index);
  return index;
}

int DX12DrawLayer::LoadTextureFromMemory(const uint8_t* ddsData, size_t size)
{
  if (!g_ready || ddsData == nullptr || size == 0)
    return -1;

  Texture texture;
  if (!LoadDDSFromBuffer(Neuron::byte_buffer_t(ddsData, ddsData + size), texture))
    return -1;

  const int index = static_cast<int>(g_textures.size());
  g_textures.push_back(std::move(texture));
  return index;
}

void DX12DrawLayer::SetTexturePage(int pageId, int textureIndex)
{
  if (pageId >= 0 && pageId < kMaxTexturePages)
    g_texturePages[pageId] = textureIndex;
}

bool DX12DrawLayer::GetTextureSize(int textureIndex, uint32_t& width, uint32_t& height)
{
  if (textureIndex < 0 || textureIndex >= static_cast<int>(g_textures.size()))
    return false;
  width = g_textures[textureIndex].width;
  height = g_textures[textureIndex].height;
  return true;
}

D3D12_GPU_DESCRIPTOR_HANDLE DX12DrawLayer::GetTextureSRV(int textureIndex)
{
  if (textureIndex < 0 || textureIndex >= static_cast<int>(g_textures.size()))
    textureIndex = kDefaultTexture;
  return g_textures[textureIndex].srv;
}

void DX12DrawLayer::DrawImageRegion(int pageId, int srcX, int srcY, int srcWidth, int srcHeight, float dstLeft,
                                    float dstTop, float dstRight, float dstBottom, uint32_t color, BlendMode blend)
{
  if (!g_ready || pageId < 0 || pageId >= kMaxTexturePages)
    return;

  const int textureIndex = g_texturePages[pageId];
  if (textureIndex < 0 || textureIndex >= static_cast<int>(g_textures.size()))
    return; // texture page not loaded

  const Texture& tex = g_textures[textureIndex];
  if (tex.width == 0 || tex.height == 0)
    return;

  const float invW = 1.0f / static_cast<float>(tex.width);
  const float invH = 1.0f / static_cast<float>(tex.height);
  DrawTexturedQuad(dstLeft, dstTop, dstRight, dstBottom, static_cast<float>(srcX) * invW,
                   static_cast<float>(srcY) * invH, static_cast<float>(srcX + srcWidth) * invW,
                   static_cast<float>(srcY + srcHeight) * invH, color, blend, textureIndex);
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
  fb.worldVertexOffset = 0;
  fb.worldConstantOffset = 0;

  // Drop any transparent draws left unflushed (defensive -- normally
  // FlushWorldTransparent empties these at the end of the world pass).
  g_deferredDraws.clear();
  g_deferredVerts.clear();

  // Refresh the pixel-to-clip transform from the current back-buffer size.
  const D3D12_VIEWPORT viewport = Core::GetScreenViewport();
  fb.constantData->scaleX = 2.0f / viewport.Width;
  fb.constantData->scaleY = -2.0f / viewport.Height;
  fb.constantData->biasX = -1.0f;
  fb.constantData->biasY = 1.0f;
}

// Append a 4-vertex quad (triangle strip) to the current frame's dynamic
// vertex buffer and record the draw.
static void SubmitQuad(const UIVertex (&verts)[4], DX12DrawLayer::BlendMode blend, int textureIndex)
{
  if (textureIndex < 0 || textureIndex >= static_cast<int>(g_textures.size()))
    textureIndex = DX12DrawLayer::kDefaultTexture;

  FrameBuffers& fb = g_frames[g_currentFrame];
  constexpr UINT kQuadBytes = 4 * sizeof(UIVertex);
  if (fb.vertexOffset + kQuadBytes > kVertexBufferBytes)
    return; // dynamic vertex buffer full for this frame

  memcpy(fb.vertexData + fb.vertexOffset, verts, kQuadBytes);

  D3D12_VERTEX_BUFFER_VIEW vbView;
  vbView.BufferLocation = fb.vertexBuffer->GetGPUVirtualAddress() + fb.vertexOffset;
  vbView.SizeInBytes = kQuadBytes;
  vbView.StrideInBytes = sizeof(UIVertex);
  fb.vertexOffset += kQuadBytes;

  auto* commandList = Core::GetCommandList();
  const D3D12_VIEWPORT viewport = Core::GetScreenViewport();
  const D3D12_RECT scissor = g_scissorRect;

  commandList->SetGraphicsRootSignature(g_rootSig->GetSignature());
  commandList->SetPipelineState(g_pso[static_cast<UINT>(blend)]->GetPipelineStateObject());
  commandList->SetGraphicsRootConstantBufferView(0, fb.constantBuffer->GetGPUVirtualAddress());
  commandList->SetGraphicsRootDescriptorTable(1, g_textures[textureIndex].srv);
  commandList->RSSetViewports(1, &viewport);
  commandList->RSSetScissorRects(1, &scissor);
  commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
  commandList->IASetVertexBuffers(0, 1, &vbView);
  commandList->DrawInstanced(4, 1, 0, 0);
}

void DX12DrawLayer::DrawTexturedQuad(float left, float top, float right, float bottom, float u0, float v0, float u1,
                                     float v1, uint32_t color, BlendMode blend, int textureIndex)
{
  if (!g_ready)
    return;

  const UIVertex verts[4] = {
    {left, top, 0.0f, 1.0f, color, 0u, u0, v0},
    {right, top, 0.0f, 1.0f, color, 0u, u1, v0},
    {left, bottom, 0.0f, 1.0f, color, 0u, u0, v1},
    {right, bottom, 0.0f, 1.0f, color, 0u, u1, v1},
  };
  SubmitQuad(verts, blend, textureIndex);
}

void DX12DrawLayer::DrawQuad(float left, float top, float right, float bottom, uint32_t color, BlendMode blend,
                             int textureIndex)
{
  DrawTexturedQuad(left, top, right, bottom, 0.0f, 0.0f, 1.0f, 1.0f, color, blend, textureIndex);
}

void DX12DrawLayer::DrawLine(float x0, float y0, float x1, float y1, float thickness, uint32_t color, BlendMode blend)
{
  if (!g_ready)
    return;

  const float dx = x1 - x0;
  const float dy = y1 - y0;
  const float length = sqrtf(dx * dx + dy * dy);
  if (length < 1e-4f)
    return;

  // Perpendicular offset, half the thickness to each side of the line.
  const float nx = -dy / length * (thickness * 0.5f);
  const float ny = dx / length * (thickness * 0.5f);

  const UIVertex verts[4] = {
    {x0 + nx, y0 + ny, 0.0f, 1.0f, color, 0u, 0.0f, 0.0f},
    {x1 + nx, y1 + ny, 0.0f, 1.0f, color, 0u, 1.0f, 0.0f},
    {x0 - nx, y0 - ny, 0.0f, 1.0f, color, 0u, 0.0f, 1.0f},
    {x1 - nx, y1 - ny, 0.0f, 1.0f, color, 0u, 1.0f, 1.0f},
  };
  SubmitQuad(verts, blend, kDefaultTexture);
}

void DX12DrawLayer::DrawRectOutline(float left, float top, float right, float bottom, float thickness, uint32_t color,
                                    BlendMode blend)
{
  if (!g_ready)
    return;

  DrawQuad(left, top, right, top + thickness, color, blend);       // top edge
  DrawQuad(left, bottom - thickness, right, bottom, color, blend); // bottom edge
  DrawQuad(left, top, left + thickness, bottom, color, blend);     // left edge
  DrawQuad(right - thickness, top, right, bottom, color, blend);   // right edge
}

void DX12DrawLayer::DrawTriangle(float x0, float y0, uint32_t color0, float x1, float y1, uint32_t color1, float x2,
                                 float y2, uint32_t color2, BlendMode blend)
{
  if (!g_ready)
    return;

  // A 4-vertex strip with the last vertex doubled draws one triangle; the
  // second (degenerate) triangle has zero area and is not rasterized.
  const UIVertex verts[4] = {
    {x0, y0, 0.0f, 1.0f, color0, 0u, 0.0f, 0.0f},
    {x1, y1, 0.0f, 1.0f, color1, 0u, 1.0f, 0.0f},
    {x2, y2, 0.0f, 1.0f, color2, 0u, 0.0f, 1.0f},
    {x2, y2, 0.0f, 1.0f, color2, 0u, 0.0f, 1.0f},
  };
  SubmitQuad(verts, blend, kDefaultTexture);
}

void DX12DrawLayer::SetWorldProjection(float perspX, float perspY, float centreX, float centreY, float farZ)
{
  // The legacy projection is screen.x = centreX + eye.x*perspX/eye.z (and the
  // y analogue) -- a perspective projection whose principal point (centreX/Y)
  // need not be the viewport centre (button renders move it). Build it as a
  // standard off-centre perspective matrix (row-vector * row-major; eye.z runs
  // into the screen so w = eye.z) with standard hyperbolic depth over
  // [kWorldNearZ, farZ]:
  //   ndc.x = (2perspX/w)(eye.x/eye.z) + (2centreX/w - 1)
  //   ndc.y = (2perspY/h)(eye.y/eye.z) + (1 - 2centreY/h)
  const D3D12_VIEWPORT vp = Core::GetScreenViewport();
  const float w = vp.Width > 0.0f ? vp.Width : 1.0f;
  const float h = vp.Height > 0.0f ? vp.Height : 1.0f;
  const float nearZ = kWorldNearZ;
  const float farClip = farZ > nearZ ? farZ : nearZ + 1.0f;
  const float zRange = farClip - nearZ;

  float* m = g_worldProjection;
  for (int i = 0; i < 16; ++i)
    m[i] = 0.0f;
  m[0]  = 2.0f * perspX / w;
  m[5]  = 2.0f * perspY / h;
  m[8]  = 2.0f * centreX / w - 1.0f;   // principal-point offset, folded on eye.z
  m[9]  = 1.0f - 2.0f * centreY / h;
  m[10] = farClip / zRange;            // standard D3D left-handed hyperbolic depth
  m[11] = 1.0f;                        // w = eye.z
  m[14] = -nearZ * farClip / zRange;
}

const float* DX12DrawLayer::GetWorldProjectionMatrix()
{
  return g_worldProjection;
}

void DX12DrawLayer::SetScissor(int left, int top, int right, int bottom)
{
  g_scissorRect.left   = static_cast<LONG>(left < 0 ? 0 : left);
  g_scissorRect.top    = static_cast<LONG>(top  < 0 ? 0 : top);
  g_scissorRect.right  = static_cast<LONG>(right  < left ? left : right);
  g_scissorRect.bottom = static_cast<LONG>(bottom < top  ? top  : bottom);
}

// Record one world draw into the current frame's buffers and command list.
// The constant data (modelview, projection, alpha ref) is supplied ready-made
// so deferred draws keep the projection from when they were issued.
static void RecordWorld(const WorldConstants& cbData, const World3DVertex* verts, int vertexCount, int pageId,
                        DX12DrawLayer::BlendMode blend, const D3D12_RECT& scissor)
{
  int textureIndex = DX12DrawLayer::kDefaultTexture;
  if (pageId >= 0 && pageId < kMaxTexturePages)
  {
    const int mapped = g_texturePages[pageId];
    if (mapped >= 0 && mapped < static_cast<int>(g_textures.size()))
      textureIndex = mapped;
  }

  FrameBuffers& fb = g_frames[g_currentFrame];
  const UINT bytes = static_cast<UINT>(vertexCount) * sizeof(World3DVertex);
  if (fb.worldVertexOffset + bytes > kWorldVertexBufferBytes)
    return; // world vertex buffer full this frame
  if (fb.worldConstantOffset + kWorldConstantSlotBytes > kWorldConstantBufferBytes)
    return; // world constant buffer full this frame

  // Copy the geometry, normalising the texel uv against the resolved texture.
  const Texture& tex = g_textures[textureIndex];
  const float invW = tex.width > 0 ? 1.0f / static_cast<float>(tex.width) : 1.0f;
  const float invH = tex.height > 0 ? 1.0f / static_cast<float>(tex.height) : 1.0f;
  auto* dst = reinterpret_cast<World3DVertex*>(fb.worldVertexData + fb.worldVertexOffset);
  for (int n = 0; n < vertexCount; ++n)
  {
    dst[n] = verts[n];
    dst[n].u = verts[n].u * invW;
    dst[n].v = verts[n].v * invH;
  }

  *reinterpret_cast<WorldConstants*>(fb.worldConstantData + fb.worldConstantOffset) = cbData;

  D3D12_VERTEX_BUFFER_VIEW vbView;
  vbView.BufferLocation = fb.worldVertexBuffer->GetGPUVirtualAddress() + fb.worldVertexOffset;
  vbView.SizeInBytes = bytes;
  vbView.StrideInBytes = sizeof(World3DVertex);
  const D3D12_GPU_VIRTUAL_ADDRESS cbAddr = fb.worldConstantBuffer->GetGPUVirtualAddress() + fb.worldConstantOffset;

  fb.worldVertexOffset += bytes;
  fb.worldConstantOffset += kWorldConstantSlotBytes;

  auto* commandList = Core::GetCommandList();
  const D3D12_VIEWPORT viewport = Core::GetScreenViewport();

  commandList->SetGraphicsRootSignature(g_rootSig->GetSignature());
  commandList->SetPipelineState(g_pso3D[static_cast<UINT>(blend)]->GetPipelineStateObject());
  commandList->SetGraphicsRootConstantBufferView(0, cbAddr);
  commandList->SetGraphicsRootDescriptorTable(1, g_textures[textureIndex].srv);
  commandList->RSSetViewports(1, &viewport);
  commandList->RSSetScissorRects(1, &scissor);
  commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
  commandList->IASetVertexBuffers(0, 1, &vbView);
  commandList->DrawInstanced(static_cast<UINT>(vertexCount), 1, 0, 0);
}

void DX12DrawLayer::DrawWorldGeometry(const World3DVertex* verts, int vertexCount, const float* modelView, int pageId,
                                      BlendMode blend)
{
  if (!g_ready || verts == nullptr || modelView == nullptr || vertexCount < 3)
    return;
  vertexCount -= vertexCount % 3; // whole triangles only

  WorldConstants cb;
  memcpy(cb.modelView, modelView, sizeof(cb.modelView));
  memcpy(cb.projection, g_worldProjection, sizeof(cb.projection));
  // Opaque world geometry alpha-tests at 0.5 (the DX9 colour-key / DDS-cutout
  // equivalent); blended geometry relies on the blend instead.
  cb.alphaRef = (blend == BlendMode::Opaque) ? 0.5f : 0.0f;
  cb.pad0 = cb.pad1 = cb.pad2 = 0.0f;

  // Opaque geometry records immediately. Translucent / additive geometry is
  // deferred and replayed by FlushWorldTransparent after all opaque world
  // geometry, so it cannot be overwritten by, or punch depth holes in, the
  // opaque scene.
  if (blend == BlendMode::Opaque)
  {
    RecordWorld(cb, verts, vertexCount, pageId, blend, g_scissorRect);
    return;
  }

  DeferredDraw d;
  d.cb = cb;
  d.scissor = g_scissorRect;
  d.vertOffset = static_cast<UINT>(g_deferredVerts.size());
  d.vertCount = vertexCount;
  d.pageId = pageId;
  d.blend = blend;
  g_deferredVerts.insert(g_deferredVerts.end(), verts, verts + vertexCount);
  g_deferredDraws.push_back(d);
}

void DX12DrawLayer::FlushWorldTransparent()
{
  if (!g_ready)
    return;
  for (const DeferredDraw& d : g_deferredDraws)
    RecordWorld(d.cb, &g_deferredVerts[d.vertOffset], d.vertCount, d.pageId, d.blend, d.scissor);
  g_deferredDraws.clear();
  g_deferredVerts.clear();
}

void DX12DrawLayer::ClearWorldDepthRegion(int x, int y, int width, int height)
{
  if (!g_ready || width <= 0 || height <= 0)
    return;

  const D3D12_VIEWPORT vp = Core::GetScreenViewport();
  D3D12_RECT rect;
  rect.left = x < 0 ? 0 : x;
  rect.top = y < 0 ? 0 : y;
  rect.right = x + width;
  rect.bottom = y + height;
  if (rect.right > static_cast<LONG>(vp.Width))
    rect.right = static_cast<LONG>(vp.Width);
  if (rect.bottom > static_cast<LONG>(vp.Height))
    rect.bottom = static_cast<LONG>(vp.Height);
  if (rect.right <= rect.left || rect.bottom <= rect.top)
    return;

  Core::GetCommandList()->ClearDepthStencilView(Core::GetDepthStencilView(), D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 1, &rect);
}

void DX12DrawLayer::UpdateRadarTexture(int pageId, const uint8_t* bgra, uint32_t width, uint32_t height)
{
  if (!g_ready || bgra == nullptr || width == 0 || height == 0)
    return;
  if (width > kRadarMaxSize || height > kRadarMaxSize)
    return;

  // Lazily create the radar texture and register it as a texture page.
  if (g_radarTextureIndex < 0)
  {
    g_radarTextureIndex = static_cast<int>(g_textures.size());
    g_textures.push_back(CreateRadarTexture(width, height));
    if (pageId >= 0 && pageId < kMaxTexturePages)
      g_texturePages[pageId] = g_radarTextureIndex;
    g_radarTextureState = D3D12_RESOURCE_STATE_COPY_DEST;
  }

  FrameBuffers& fb = g_frames[g_currentFrame];

  // Copy the radar pixels into this frame's staging buffer, forcing alpha
  // opaque so the minimap is not blended away (the source alpha channel is
  // the DX9 colour-key, not coverage).
  for (uint32_t y = 0; y < height; ++y)
  {
    const uint32_t* srcRow = reinterpret_cast<const uint32_t*>(bgra) + static_cast<size_t>(y) * width;
    uint32_t* dstRow = reinterpret_cast<uint32_t*>(fb.radarUploadData + static_cast<size_t>(y) * kRadarUploadRowPitch);
    for (uint32_t x = 0; x < width; ++x)
      dstRow[x] = srcRow[x] | 0xFF000000u;
  }

  ID3D12Resource* radar = g_textures[g_radarTextureIndex].resource.get();
  auto* commandList = Core::GetCommandList();

  if (g_radarTextureState != D3D12_RESOURCE_STATE_COPY_DEST)
  {
    const auto toCopyDest =
      CD3DX12_RESOURCE_BARRIER::Transition(radar, g_radarTextureState, D3D12_RESOURCE_STATE_COPY_DEST);
    commandList->ResourceBarrier(1, &toCopyDest);
  }

  D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint = {};
  footprint.Offset = 0;
  footprint.Footprint.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
  footprint.Footprint.Width = width;
  footprint.Footprint.Height = height;
  footprint.Footprint.Depth = 1;
  footprint.Footprint.RowPitch = kRadarUploadRowPitch;
  const CD3DX12_TEXTURE_COPY_LOCATION src(fb.radarUpload.get(), footprint);
  const CD3DX12_TEXTURE_COPY_LOCATION dst(radar, 0u);
  commandList->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);

  const auto toRead = CD3DX12_RESOURCE_BARRIER::Transition(
    radar, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
  commandList->ResourceBarrier(1, &toRead);
  g_radarTextureState = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
}
