#include "pch.h"

#include "SpriteRenderer.h"

#include "DdsTexture.h"
#include "GraphicsDevice.h"
#include "SwapChain.h"

#include "CompiledShader/OverlayPS.h"
#include "CompiledShader/OverlayVS.h"
#include "CompiledShader/SpritesPS.h"
#include "CompiledShader/SpritesVS.h"
#include "CompiledShader/UpscalePS.h"
#include "CompiledShader/UpscaleVS.h"

#include <algorithm>
#include <bit>
#include <cstring>

using Microsoft::WRL::ComPtr;

namespace Neuron
{

namespace
{

// Root parameters, in the order CreateRootSignature declares them.
constexpr UINT ROOT_CONSTANTS = 0;        // b0: five 32-bit values; each shader reads its own layout
constexpr UINT ROOT_INSTANCES = 1;        // t0, space0: the frame's SpriteInstance, then OverlayInstance, structured buffer
constexpr UINT ROOT_TEXTURE_TABLE = 2;    // t0..t127, space1: the texture table
constexpr UINT ROOT_RAMPS = 3;            // b1: the colour ramps, read by the sprite pixel shader
constexpr UINT64 RAMP_BUFFER_BYTES = 256; // a constant buffer's size is a multiple of 256
constexpr UINT ROOT_CONSTANT_COUNT = 5;

D3D12_RESOURCE_BARRIER Transition(ID3D12Resource* _resource, D3D12_RESOURCE_STATES _before, D3D12_RESOURCE_STATES _after) noexcept
{
  D3D12_RESOURCE_BARRIER barrier{};
  barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
  barrier.Transition.pResource = _resource;
  barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
  barrier.Transition.StateBefore = _before;
  barrier.Transition.StateAfter = _after;
  return barrier;
}

D3D12_HEAP_PROPERTIES HeapProperties(D3D12_HEAP_TYPE _type) noexcept
{
  D3D12_HEAP_PROPERTIES properties{};
  properties.Type = _type;
  properties.CreationNodeMask = 1;
  properties.VisibleNodeMask = 1;
  return properties;
}

D3D12_RESOURCE_DESC BufferDesc(UINT64 _sizeBytes) noexcept
{
  D3D12_RESOURCE_DESC desc{};
  desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
  desc.Width = _sizeBytes;
  desc.Height = 1;
  desc.DepthOrArraySize = 1;
  desc.MipLevels = 1;
  desc.Format = DXGI_FORMAT_UNKNOWN;
  desc.SampleDesc.Count = 1;
  desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
  return desc;
}

D3D12_RESOURCE_DESC TextureDesc(std::uint32_t _widthPixels, std::uint32_t _heightPixels, D3D12_RESOURCE_FLAGS _flags) noexcept
{
  D3D12_RESOURCE_DESC desc{};
  desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
  desc.Width = _widthPixels;
  desc.Height = _heightPixels;
  desc.DepthOrArraySize = 1;
  desc.MipLevels = 1;
  desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
  desc.SampleDesc.Count = 1;
  desc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
  desc.Flags = _flags;
  return desc;
}

D3D12_SHADER_RESOURCE_VIEW_DESC TextureViewDesc() noexcept
{
  D3D12_SHADER_RESOURCE_VIEW_DESC desc{};
  desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
  desc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
  desc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
  desc.Texture2D.MipLevels = 1;
  return desc;
}

template <std::size_t Size> D3D12_SHADER_BYTECODE Bytecode(const unsigned char (&_code)[Size]) noexcept
{
  return {_code, Size};
}

D3D12_GRAPHICS_PIPELINE_STATE_DESC PipelineDesc(ID3D12RootSignature* _rootSignature, D3D12_SHADER_BYTECODE _vertexShader,
                                                D3D12_SHADER_BYTECODE _pixelShader, bool _blendByAlpha = false) noexcept
{
  D3D12_GRAPHICS_PIPELINE_STATE_DESC desc{};
  desc.pRootSignature = _rootSignature;
  desc.VS = _vertexShader;
  desc.PS = _pixelShader;

  // The art and the overlay blend by alpha, straight alpha, back to front in the CPU's order (ADR-001, ADR-002): a texel
  // at alpha 1 replaces what is below, one at 0 is discarded, anything between mixes. The target's own alpha is blended
  // the same way, so a frame cleared opaque stays opaque for the upscale pass (ADR-009). The upscale pass replaces.
  D3D12_RENDER_TARGET_BLEND_DESC& blend = desc.BlendState.RenderTarget[0];
  blend.BlendEnable = _blendByAlpha ? TRUE : FALSE;
  blend.LogicOpEnable = FALSE;
  blend.SrcBlend = _blendByAlpha ? D3D12_BLEND_SRC_ALPHA : D3D12_BLEND_ONE;
  blend.DestBlend = _blendByAlpha ? D3D12_BLEND_INV_SRC_ALPHA : D3D12_BLEND_ZERO;
  blend.BlendOp = D3D12_BLEND_OP_ADD;
  blend.SrcBlendAlpha = D3D12_BLEND_ONE;
  blend.DestBlendAlpha = _blendByAlpha ? D3D12_BLEND_INV_SRC_ALPHA : D3D12_BLEND_ZERO;
  blend.BlendOpAlpha = D3D12_BLEND_OP_ADD;
  blend.LogicOp = D3D12_LOGIC_OP_NOOP;
  blend.RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
  desc.SampleMask = UINT_MAX;

  desc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
  desc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
  desc.RasterizerState.DepthClipEnable = TRUE;

  // No depth buffer: the order comes from the CPU (NeuronClient/DrawOrder.h).
  desc.DepthStencilState.DepthEnable = FALSE;
  desc.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;
  desc.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_ALWAYS;
  desc.DepthStencilState.StencilEnable = FALSE;
  const D3D12_DEPTH_STENCILOP_DESC keep{D3D12_STENCIL_OP_KEEP, D3D12_STENCIL_OP_KEEP, D3D12_STENCIL_OP_KEEP, D3D12_COMPARISON_FUNC_ALWAYS};
  desc.DepthStencilState.FrontFace = keep;
  desc.DepthStencilState.BackFace = keep;

  desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
  desc.NumRenderTargets = 1;
  desc.RTVFormats[0] = DXGI_FORMAT_B8G8R8A8_UNORM;
  desc.SampleDesc.Count = 1;
  return desc;
}

std::array<float, 4> ColorFromBgra(std::uint32_t _bgra) noexcept
{
  const auto channel = [_bgra](int _shift) { return static_cast<float>((_bgra >> _shift) & 0xFFu) / 255.0f; };
  return {channel(16), channel(8), channel(0), channel(24)};
}

} // namespace

SpriteRenderer::~SpriteRenderer()
{
  if (m_device != nullptr)
  {
    m_device->WaitForIdle();
  }
}

bool SpriteRenderer::Create(GraphicsDevice& _device, std::uint32_t _clearColorBgra, std::string& _outError)
{
  m_device = &_device;
  m_clearColor = ColorFromBgra(_clearColorBgra);
  ID3D12Device* device = _device.Device();

  if (!CreateRootSignature(_outError) || !CreatePipelines(_outError))
  {
    return false;
  }

  D3D12_DESCRIPTOR_HEAP_DESC tableDesc{};
  tableDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
  tableDesc.NumDescriptors = TEXTURE_TABLE_SIZE;
  tableDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
  HRESULT result = device->CreateDescriptorHeap(&tableDesc, IID_PPV_ARGS(&m_textureTable));
  if (FAILED(result))
  {
    _outError = "CreateDescriptorHeap (textures) failed: " + HresultText(result);
    return false;
  }
  m_tableStrideBytes = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);

  // Every slot holds a valid view from the start, as resource binding tier 1 hardware requires of a bound table.
  const D3D12_SHADER_RESOURCE_VIEW_DESC nullView = TextureViewDesc();
  for (std::uint32_t slot = 0; slot < TEXTURE_TABLE_SIZE; ++slot)
  {
    device->CreateShaderResourceView(nullptr, &nullView, TableSlot(slot));
  }

  const D3D12_HEAP_PROPERTIES uploadHeap = HeapProperties(D3D12_HEAP_TYPE_UPLOAD);
  const D3D12_RESOURCE_DESC instanceDesc = BufferDesc(static_cast<UINT64>(MAX_SPRITES_PER_FRAME) * sizeof(SpriteInstance));
  const D3D12_RESOURCE_DESC overlayDesc = BufferDesc(static_cast<UINT64>(MAX_OVERLAYS_PER_FRAME) * sizeof(OverlayInstance));
  for (FrameResources& frame : m_frames)
  {
    result = device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&frame.allocator));
    if (FAILED(result))
    {
      _outError = "CreateCommandAllocator failed: " + HresultText(result);
      return false;
    }
    result = device->CreateCommittedResource(&uploadHeap, D3D12_HEAP_FLAG_NONE, &instanceDesc, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
                                             IID_PPV_ARGS(&frame.instanceBuffer));
    if (FAILED(result))
    {
      _outError = "CreateCommittedResource (instances) failed: " + HresultText(result);
      return false;
    }
    const D3D12_RANGE nothingRead{0, 0};
    void* mapped = nullptr;
    result = frame.instanceBuffer->Map(0, &nothingRead, &mapped);
    if (FAILED(result))
    {
      _outError = "Map (instances) failed: " + HresultText(result);
      return false;
    }
    frame.mappedInstances = static_cast<SpriteInstance*>(mapped);

    result = device->CreateCommittedResource(&uploadHeap, D3D12_HEAP_FLAG_NONE, &overlayDesc, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
                                             IID_PPV_ARGS(&frame.overlayBuffer));
    if (FAILED(result))
    {
      _outError = "CreateCommittedResource (overlays) failed: " + HresultText(result);
      return false;
    }
    result = frame.overlayBuffer->Map(0, &nothingRead, &mapped);
    if (FAILED(result))
    {
      _outError = "Map (overlays) failed: " + HresultText(result);
      return false;
    }
    frame.mappedOverlays = static_cast<OverlayInstance*>(mapped);

    const D3D12_RESOURCE_DESC rampDesc = BufferDesc(RAMP_BUFFER_BYTES);
    result = device->CreateCommittedResource(&uploadHeap, D3D12_HEAP_FLAG_NONE, &rampDesc, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
                                             IID_PPV_ARGS(&frame.rampBuffer));
    if (FAILED(result))
    {
      _outError = "CreateCommittedResource (ramps) failed: " + HresultText(result);
      return false;
    }
    result = frame.rampBuffer->Map(0, &nothingRead, &mapped);
    if (FAILED(result))
    {
      _outError = "Map (ramps) failed: " + HresultText(result);
      return false;
    }
    frame.mappedRamps = static_cast<std::uint32_t*>(mapped);
  }

  result = device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, m_frames[0].allocator.Get(), nullptr, IID_PPV_ARGS(&m_commandList));
  if (FAILED(result))
  {
    _outError = "CreateCommandList failed: " + HresultText(result);
    return false;
  }
  m_commandList->Close();
  m_queued.reserve(1024);
  m_queuedOverlays.reserve(1024);
  return true;
}

bool SpriteRenderer::CreateRootSignature(std::string& _outError)
{
  std::array<D3D12_ROOT_PARAMETER, 4> parameters{};

  parameters[ROOT_CONSTANTS].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
  parameters[ROOT_CONSTANTS].Constants.ShaderRegister = 0;
  parameters[ROOT_CONSTANTS].Constants.RegisterSpace = 0;
  parameters[ROOT_CONSTANTS].Constants.Num32BitValues = ROOT_CONSTANT_COUNT;
  parameters[ROOT_CONSTANTS].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

  parameters[ROOT_INSTANCES].ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV;
  parameters[ROOT_INSTANCES].Descriptor.ShaderRegister = 0;
  parameters[ROOT_INSTANCES].Descriptor.RegisterSpace = 0;
  parameters[ROOT_INSTANCES].ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;

  D3D12_DESCRIPTOR_RANGE textures{};
  textures.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
  textures.NumDescriptors = TEXTURE_TABLE_SIZE;
  textures.BaseShaderRegister = 0;
  textures.RegisterSpace = 1;
  textures.OffsetInDescriptorsFromTableStart = 0;
  parameters[ROOT_TEXTURE_TABLE].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
  parameters[ROOT_TEXTURE_TABLE].DescriptorTable.NumDescriptorRanges = 1;
  parameters[ROOT_TEXTURE_TABLE].DescriptorTable.pDescriptorRanges = &textures;
  parameters[ROOT_TEXTURE_TABLE].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

  parameters[ROOT_RAMPS].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
  parameters[ROOT_RAMPS].Descriptor.ShaderRegister = 1;
  parameters[ROOT_RAMPS].Descriptor.RegisterSpace = 0;
  parameters[ROOT_RAMPS].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

  // One sampler, read by the upscale pass alone, which blends neighbouring art pixels only where they meet on a window
  // pixel (UpscalePS.hlsl, ADR-009). Sprites still read every texel with Load, so no filtering reaches the art itself.
  D3D12_STATIC_SAMPLER_DESC sampler{};
  sampler.Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
  sampler.AddressU = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
  sampler.AddressV = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
  sampler.AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
  sampler.ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER;
  sampler.MaxLOD = D3D12_FLOAT32_MAX;
  sampler.ShaderRegister = 0;
  sampler.RegisterSpace = 0;
  sampler.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
  D3D12_ROOT_SIGNATURE_DESC desc{};
  desc.NumParameters = static_cast<UINT>(parameters.size());
  desc.pParameters = parameters.data();
  desc.NumStaticSamplers = 1;
  desc.pStaticSamplers = &sampler;
  desc.Flags = D3D12_ROOT_SIGNATURE_FLAG_DENY_HULL_SHADER_ROOT_ACCESS | D3D12_ROOT_SIGNATURE_FLAG_DENY_DOMAIN_SHADER_ROOT_ACCESS |
               D3D12_ROOT_SIGNATURE_FLAG_DENY_GEOMETRY_SHADER_ROOT_ACCESS;

  ComPtr<ID3DBlob> serialized;
  ComPtr<ID3DBlob> errors;
  HRESULT result = D3D12SerializeRootSignature(&desc, D3D_ROOT_SIGNATURE_VERSION_1, &serialized, &errors);
  if (FAILED(result))
  {
    _outError = "D3D12SerializeRootSignature failed: " + HresultText(result);
    if (errors != nullptr)
    {
      _outError += " ";
      _outError += static_cast<const char*>(errors->GetBufferPointer());
    }
    return false;
  }
  result =
    m_device->Device()->CreateRootSignature(0, serialized->GetBufferPointer(), serialized->GetBufferSize(), IID_PPV_ARGS(&m_rootSignature));
  if (FAILED(result))
  {
    _outError = "CreateRootSignature failed: " + HresultText(result);
    return false;
  }
  return true;
}

bool SpriteRenderer::CreatePipelines(std::string& _outError)
{
  const D3D12_GRAPHICS_PIPELINE_STATE_DESC spriteDesc =
    PipelineDesc(m_rootSignature.Get(), Bytecode(g_SpritesVS), Bytecode(g_SpritesPS), true);
  HRESULT result = m_device->Device()->CreateGraphicsPipelineState(&spriteDesc, IID_PPV_ARGS(&m_spritePipeline));
  if (FAILED(result))
  {
    _outError = "CreateGraphicsPipelineState (sprites) failed: " + HresultText(result);
    return false;
  }
  const D3D12_GRAPHICS_PIPELINE_STATE_DESC upscaleDesc = PipelineDesc(m_rootSignature.Get(), Bytecode(g_UpscaleVS), Bytecode(g_UpscalePS));
  result = m_device->Device()->CreateGraphicsPipelineState(&upscaleDesc, IID_PPV_ARGS(&m_upscalePipeline));
  if (FAILED(result))
  {
    _outError = "CreateGraphicsPipelineState (upscale) failed: " + HresultText(result);
    return false;
  }
  const D3D12_GRAPHICS_PIPELINE_STATE_DESC overlayDesc =
    PipelineDesc(m_rootSignature.Get(), Bytecode(g_OverlayVS), Bytecode(g_OverlayPS), true);
  result = m_device->Device()->CreateGraphicsPipelineState(&overlayDesc, IID_PPV_ARGS(&m_overlayPipeline));
  if (FAILED(result))
  {
    _outError = "CreateGraphicsPipelineState (overlay) failed: " + HresultText(result);
    return false;
  }
  return true;
}

bool SpriteRenderer::Resize(int _windowWidthPixels, int _windowHeightPixels, float _furthestZoom, std::string& _outError)
{
  // The furthest zoom needs the most art pixels; every closer zoom draws into the top-left corner of the same image.
  const ViewLayout furthest = ComputeViewLayout(_windowWidthPixels, _windowHeightPixels, _furthestZoom);
  if (m_internalImage == nullptr || !(furthest.viewPixels == m_imagePixels))
  {
    // The old image may still be read by a frame in flight, and slot 0 of the table still points at it.
    m_device->WaitForIdle();
    m_internalImage.Reset();
    if (!CreateInternalImage(furthest.viewPixels, _outError))
    {
      return false;
    }
    m_imagePixels = furthest.viewPixels;
  }
  m_furthestZoom = furthest.zoom;
  m_layout = ComputeViewLayout(_windowWidthPixels, _windowHeightPixels, std::clamp(m_layout.zoom, m_furthestZoom, 1.0f));
  return true;
}

void SpriteRenderer::SetZoom(float _zoom) noexcept
{
  m_layout =
    ComputeViewLayout(m_layout.windowPixels.widthPixels, m_layout.windowPixels.heightPixels, std::clamp(_zoom, m_furthestZoom, 1.0f));
}

bool SpriteRenderer::CreateInternalImage(PixelSize _viewPixels, std::string& _outError)
{
  ID3D12Device* device = m_device->Device();
  const D3D12_HEAP_PROPERTIES defaultHeap = HeapProperties(D3D12_HEAP_TYPE_DEFAULT);
  const D3D12_RESOURCE_DESC desc =
    TextureDesc(static_cast<std::uint32_t>(_viewPixels.widthPixels), static_cast<std::uint32_t>(_viewPixels.heightPixels),
                D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET);

  // The colour every frame clears to, so the clear takes the fast path (and the debug layer has nothing to say about it).
  D3D12_CLEAR_VALUE clearValue{};
  clearValue.Format = desc.Format;
  std::copy(m_clearColor.begin(), m_clearColor.end(), std::begin(clearValue.Color));
  HRESULT result = device->CreateCommittedResource(&defaultHeap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
                                                   &clearValue, IID_PPV_ARGS(&m_internalImage));
  if (FAILED(result))
  {
    _outError = "CreateCommittedResource (internal image) failed: " + HresultText(result);
    return false;
  }

  D3D12_DESCRIPTOR_HEAP_DESC heapDesc{};
  heapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
  heapDesc.NumDescriptors = 1;
  result = device->CreateDescriptorHeap(&heapDesc, IID_PPV_ARGS(&m_internalTargetHeap));
  if (FAILED(result))
  {
    _outError = "CreateDescriptorHeap (internal image) failed: " + HresultText(result);
    return false;
  }
  device->CreateRenderTargetView(m_internalImage.Get(), nullptr, m_internalTargetHeap->GetCPUDescriptorHandleForHeapStart());
  const D3D12_SHADER_RESOURCE_VIEW_DESC view = TextureViewDesc();
  device->CreateShaderResourceView(m_internalImage.Get(), &view, TableSlot(INTERNAL_IMAGE_SLOT));
  return true;
}

D3D12_CPU_DESCRIPTOR_HANDLE SpriteRenderer::TableSlot(std::uint32_t _slot) const
{
  D3D12_CPU_DESCRIPTOR_HANDLE handle = m_textureTable->GetCPUDescriptorHandleForHeapStart();
  handle.ptr += static_cast<SIZE_T>(_slot) * m_tableStrideBytes;
  return handle;
}

bool SpriteRenderer::LoadTexture(const DdsTexture& _texture, std::uint32_t& _outSlot, std::string& _outError)
{
  return LoadTexture(_texture.WidthPixels(), _texture.HeightPixels(), _texture.Pixels(), _outSlot, _outError);
}

bool SpriteRenderer::LoadTexture(std::uint32_t _widthPixels, std::uint32_t _heightPixels, std::span<const std::byte> _bgraPixels,
                                 std::uint32_t& _outSlot, std::string& _outError)
{
  if (m_nextSlot >= TEXTURE_TABLE_SIZE)
  {
    _outError = "the texture table is full";
    return false;
  }
  ComPtr<ID3D12Resource> texture;
  if (!UploadTexture(_widthPixels, _heightPixels, _bgraPixels, m_nextSlot, texture, _outError))
  {
    return false;
  }
  m_textures.push_back(texture);
  _outSlot = m_nextSlot++;
  return true;
}

bool SpriteRenderer::ReplaceTexture(std::uint32_t _slot, std::uint32_t _widthPixels, std::uint32_t _heightPixels,
                                    std::span<const std::byte> _bgraPixels, std::string& _outError)
{
  if (_slot == INTERNAL_IMAGE_SLOT || _slot >= m_nextSlot)
  {
    _outError = "ReplaceTexture: slot " + std::to_string(_slot) + " holds no loaded texture";
    return false;
  }
  m_device->WaitForIdle(); // a frame in flight may still read the old texels
  ComPtr<ID3D12Resource> texture;
  if (!UploadTexture(_widthPixels, _heightPixels, _bgraPixels, _slot, texture, _outError))
  {
    return false;
  }
  m_textures[_slot - 1] = texture;
  return true;
}

bool SpriteRenderer::UploadTexture(std::uint32_t _widthPixels, std::uint32_t _heightPixels, std::span<const std::byte> _bgraPixels,
                                   std::uint32_t _slot, ComPtr<ID3D12Resource>& _outTexture, std::string& _outError)
{
  const std::size_t rowPitchBytes = static_cast<std::size_t>(_widthPixels) * 4;
  if (_widthPixels == 0 || _heightPixels == 0 || _bgraPixels.size() != rowPitchBytes * _heightPixels)
  {
    _outError = "the texels do not fill a " + std::to_string(_widthPixels) + "x" + std::to_string(_heightPixels) + " texture";
    return false;
  }
  ID3D12Device* device = m_device->Device();
  const D3D12_HEAP_PROPERTIES defaultHeap = HeapProperties(D3D12_HEAP_TYPE_DEFAULT);
  const D3D12_RESOURCE_DESC desc = TextureDesc(_widthPixels, _heightPixels, D3D12_RESOURCE_FLAG_NONE);
  ComPtr<ID3D12Resource> texture;
  HRESULT result = device->CreateCommittedResource(&defaultHeap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_COPY_DEST, nullptr,
                                                   IID_PPV_ARGS(&texture));
  if (FAILED(result))
  {
    _outError = "CreateCommittedResource (texture) failed: " + HresultText(result);
    return false;
  }

  // The GPU's row pitch is aligned, so the packed rows are copied one by one into the layout it asks for.
  D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint{};
  UINT rowCount = 0;
  UINT64 rowSizeBytes = 0;
  UINT64 uploadSizeBytes = 0;
  device->GetCopyableFootprints(&desc, 0, 1, 0, &footprint, &rowCount, &rowSizeBytes, &uploadSizeBytes);

  const D3D12_HEAP_PROPERTIES uploadHeap = HeapProperties(D3D12_HEAP_TYPE_UPLOAD);
  const D3D12_RESOURCE_DESC uploadDesc = BufferDesc(uploadSizeBytes);
  ComPtr<ID3D12Resource> upload;
  result = device->CreateCommittedResource(&uploadHeap, D3D12_HEAP_FLAG_NONE, &uploadDesc, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
                                           IID_PPV_ARGS(&upload));
  if (FAILED(result))
  {
    _outError = "CreateCommittedResource (upload) failed: " + HresultText(result);
    return false;
  }
  void* mapped = nullptr;
  const D3D12_RANGE nothingRead{0, 0};
  result = upload->Map(0, &nothingRead, &mapped);
  if (FAILED(result))
  {
    _outError = "Map (upload) failed: " + HresultText(result);
    return false;
  }
  auto* destination = static_cast<std::byte*>(mapped) + footprint.Offset;
  for (UINT row = 0; row < rowCount; ++row)
  {
    std::memcpy(destination + static_cast<std::size_t>(row) * footprint.Footprint.RowPitch,
                _bgraPixels.data() + static_cast<std::size_t>(row) * rowPitchBytes, rowPitchBytes);
  }
  upload->Unmap(0, nullptr);

  ComPtr<ID3D12CommandAllocator> allocator;
  ComPtr<ID3D12GraphicsCommandList> list;
  result = device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&allocator));
  if (SUCCEEDED(result))
  {
    result = device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, allocator.Get(), nullptr, IID_PPV_ARGS(&list));
  }
  if (FAILED(result))
  {
    _outError = "creating the upload command list failed: " + HresultText(result);
    return false;
  }

  D3D12_TEXTURE_COPY_LOCATION target{};
  target.pResource = texture.Get();
  target.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
  target.SubresourceIndex = 0;
  D3D12_TEXTURE_COPY_LOCATION source{};
  source.pResource = upload.Get();
  source.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
  source.PlacedFootprint = footprint;
  list->CopyTextureRegion(&target, 0, 0, 0, &source, nullptr);
  const D3D12_RESOURCE_BARRIER ready =
    Transition(texture.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
  list->ResourceBarrier(1, &ready);
  list->Close();
  ID3D12CommandList* lists[] = {list.Get()};
  m_device->Queue()->ExecuteCommandLists(1, lists);
  m_device->WaitForIdle(); // load time only; the upload buffer can go once this returns

  const D3D12_SHADER_RESOURCE_VIEW_DESC view = TextureViewDesc();
  device->CreateShaderResourceView(texture.Get(), &view, TableSlot(_slot));
  _outTexture = texture;
  return true;
}

void SpriteRenderer::SetColorRamps(const ColorRamp& _source, std::span<const ColorRamp> _replacements) noexcept
{
  m_rampConstants.fill(0);
  std::ranges::copy(_source.stepsRgb, m_rampConstants.begin());
  m_replacementCount = static_cast<std::uint32_t>(std::min<std::size_t>(_replacements.size(), MAX_REPLACEMENT_RAMPS));
  for (std::uint32_t index = 0; index < m_replacementCount; ++index)
  {
    std::ranges::copy(_replacements[index].stepsRgb,
                      m_rampConstants.begin() + static_cast<std::ptrdiff_t>(RAMP_STEPS) * (1 + static_cast<std::ptrdiff_t>(index)));
  }
}

void SpriteRenderer::DrawOverlays(std::span<const OverlayInstance> _overlays)
{
  const std::size_t room = MAX_OVERLAYS_PER_FRAME - m_queuedOverlays.size();
  const std::size_t count = std::min(_overlays.size(), room);
  m_queuedOverlays.insert(m_queuedOverlays.end(), _overlays.begin(), _overlays.begin() + static_cast<std::ptrdiff_t>(count));
  for (OverlayInstance& overlay : std::span(m_queuedOverlays).last(count))
  {
    if (overlay.rampIndex > m_replacementCount)
    {
      overlay.rampIndex = 0; // no such ramp: as baked
    }
  }
}

void SpriteRenderer::Draw(const SpriteInstance& _sprite)
{
  if (m_queued.size() < MAX_SPRITES_PER_FRAME)
  {
    SpriteInstance& queued = m_queued.emplace_back(_sprite);
    if (queued.rampIndex > m_replacementCount)
    {
      queued.rampIndex = 0; // no such ramp: as baked
    }
  }
}

bool SpriteRenderer::RenderFrame(SwapChain& _swapChain, std::string& _outError)
{
  const auto windowWidth = static_cast<int>(_swapChain.WidthPixels());
  const auto windowHeight = static_cast<int>(_swapChain.HeightPixels());
  if (m_internalImage == nullptr || !(m_layout.windowPixels == PixelSize{windowWidth, windowHeight}))
  {
    _outError = "The renderer was not resized with the swap chain: call SpriteRenderer::Resize after SwapChain::Resize.";
    return false;
  }
  const PixelSize view = m_layout.viewPixels;

  FrameResources& frame = m_frames[m_frameIndex];
  m_device->WaitFor(frame.fenceValue);

  const auto spriteCount = static_cast<UINT>(m_queued.size());
  std::memcpy(frame.mappedInstances, m_queued.data(), m_queued.size() * sizeof(SpriteInstance));
  m_queued.clear();
  const auto overlayCount = static_cast<UINT>(m_queuedOverlays.size());
  std::memcpy(frame.mappedOverlays, m_queuedOverlays.data(), m_queuedOverlays.size() * sizeof(OverlayInstance));
  m_queuedOverlays.clear();
  std::memcpy(frame.mappedRamps, m_rampConstants.data(), sizeof(m_rampConstants));

  frame.allocator->Reset();
  m_commandList->Reset(frame.allocator.Get(), m_spritePipeline.Get());
  ID3D12GraphicsCommandList* list = m_commandList.Get();

  ID3D12DescriptorHeap* heaps[] = {m_textureTable.Get()};
  list->SetDescriptorHeaps(1, heaps);
  list->SetGraphicsRootSignature(m_rootSignature.Get());
  list->SetGraphicsRootDescriptorTable(ROOT_TEXTURE_TABLE, m_textureTable->GetGPUDescriptorHandleForHeapStart());
  list->SetGraphicsRootShaderResourceView(ROOT_INSTANCES, frame.instanceBuffer->GetGPUVirtualAddress());
  list->SetGraphicsRootConstantBufferView(ROOT_RAMPS, frame.rampBuffer->GetGPUVirtualAddress());

  // Pass 1: every sprite, 1:1, into the internal image.
  const D3D12_RESOURCE_BARRIER toTarget =
    Transition(m_internalImage.Get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET);
  list->ResourceBarrier(1, &toTarget);
  const D3D12_CPU_DESCRIPTOR_HANDLE internalTarget = m_internalTargetHeap->GetCPUDescriptorHandleForHeapStart();
  list->OMSetRenderTargets(1, &internalTarget, FALSE, nullptr);
  list->ClearRenderTargetView(internalTarget, m_clearColor.data(), 0, nullptr);
  const D3D12_VIEWPORT internalViewport{0.0f, 0.0f, static_cast<float>(view.widthPixels), static_cast<float>(view.heightPixels),
                                        0.0f, 1.0f};
  const D3D12_RECT internalScissor{0, 0, view.widthPixels, view.heightPixels};
  list->RSSetViewports(1, &internalViewport);
  list->RSSetScissorRects(1, &internalScissor);
  const std::array<std::uint32_t, ROOT_CONSTANT_COUNT> spriteConstants{std::bit_cast<std::uint32_t>(static_cast<float>(view.widthPixels)),
                                                                       std::bit_cast<std::uint32_t>(static_cast<float>(view.heightPixels)),
                                                                       0, 0, 0};
  list->SetGraphicsRoot32BitConstants(ROOT_CONSTANTS, ROOT_CONSTANT_COUNT, spriteConstants.data(), 0);
  list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
  if (spriteCount > 0)
  {
    list->DrawInstanced(4, spriteCount, 0, 0);
  }
  const D3D12_RESOURCE_BARRIER toShaderResource =
    Transition(m_internalImage.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
  list->ResourceBarrier(1, &toShaderResource);

  // Pass 2: the view at the zoom's scale, covering the window.
  ID3D12Resource* backBuffer = _swapChain.CurrentBackBuffer();
  const D3D12_RESOURCE_BARRIER toBackTarget = Transition(backBuffer, D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET);
  list->ResourceBarrier(1, &toBackTarget);
  const D3D12_CPU_DESCRIPTOR_HANDLE backTarget = _swapChain.CurrentRenderTargetView();
  list->OMSetRenderTargets(1, &backTarget, FALSE, nullptr);
  const std::array<float, 4> black{0.0f, 0.0f, 0.0f, 1.0f};
  list->ClearRenderTargetView(backTarget, black.data(), 0, nullptr);
  const D3D12_VIEWPORT windowViewport{0.0f, 0.0f, static_cast<float>(windowWidth), static_cast<float>(windowHeight), 0.0f, 1.0f};
  const D3D12_RECT windowScissor{0, 0, windowWidth, windowHeight};
  list->RSSetViewports(1, &windowViewport);
  list->RSSetScissorRects(1, &windowScissor);
  const std::array<std::uint32_t, ROOT_CONSTANT_COUNT> upscaleConstants{
    std::bit_cast<std::uint32_t>(m_layout.windowPixelsPerArtPixel), std::bit_cast<std::uint32_t>(m_layout.offsetXPixels),
    std::bit_cast<std::uint32_t>(m_layout.offsetYPixels), static_cast<std::uint32_t>(view.widthPixels),
    static_cast<std::uint32_t>(view.heightPixels)};
  list->SetPipelineState(m_upscalePipeline.Get());
  list->SetGraphicsRoot32BitConstants(ROOT_CONSTANTS, ROOT_CONSTANT_COUNT, upscaleConstants.data(), 0);
  list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
  list->DrawInstanced(3, 1, 0, 0);

  // Pass 3: the overlay, in window pixels over the scaled view, blended by alpha (ADR-021).
  if (overlayCount > 0)
  {
    const std::array<std::uint32_t, ROOT_CONSTANT_COUNT> overlayConstants{std::bit_cast<std::uint32_t>(static_cast<float>(windowWidth)),
                                                                          std::bit_cast<std::uint32_t>(static_cast<float>(windowHeight)), 0,
                                                                          0, 0};
    list->SetPipelineState(m_overlayPipeline.Get());
    list->SetGraphicsRoot32BitConstants(ROOT_CONSTANTS, ROOT_CONSTANT_COUNT, overlayConstants.data(), 0);
    list->SetGraphicsRootShaderResourceView(ROOT_INSTANCES, frame.overlayBuffer->GetGPUVirtualAddress());
    list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
    list->DrawInstanced(4, overlayCount, 0, 0);
  }
  const D3D12_RESOURCE_BARRIER toPresent = Transition(backBuffer, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT);
  list->ResourceBarrier(1, &toPresent);

  HRESULT result = list->Close();
  if (FAILED(result))
  {
    _outError = "Close (frame) failed: " + HresultText(result);
    return false;
  }
  ID3D12CommandList* lists[] = {list};
  m_device->Queue()->ExecuteCommandLists(1, lists);
  result = _swapChain.Present();
  frame.fenceValue = m_device->Signal();
  m_frameIndex = (m_frameIndex + 1) % FRAMES_IN_FLIGHT;
  if (FAILED(result))
  {
    _outError = "Present failed: " + HresultText(result) + ". The graphics device was probably removed or reset.";
    return false;
  }
  return true;
}

} // namespace Neuron
