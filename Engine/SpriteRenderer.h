// The pixel-art renderer (ADR-002): sprites drawn 1:1 into a 640 x 360 target, then shown at a whole-number scale.
#pragma once

#include "WindowsHeaders.h"

#include "IsoProjection.h"

#include <d3d12.h>
#include <dxgi1_6.h>
#include <wrl/client.h>

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace Engine
{

class DdsTexture;
class GraphicsDevice;
class SwapChain;

inline constexpr std::uint32_t FRAMES_IN_FLIGHT = 2;

// Slot 0 of the texture table is the internal image itself, read by the upscale pass; sprite sheets fill the rest.
// Must match the array size in SpritesPS.hlsl and UpscalePS.hlsl.
inline constexpr std::uint32_t TEXTURE_TABLE_SIZE = 128;
inline constexpr std::uint32_t INTERNAL_IMAGE_SLOT = 0;
inline constexpr std::uint32_t MAX_SPRITES_PER_FRAME = 16384;

/// textureSlot for a solid single-colour rectangle, such as a star.
inline constexpr std::uint32_t SOLID_COLOR_SLOT = 0xFFFFFFFF;

/// One sprite as the GPU reads it. Laid out exactly as SpriteInstance in SpritesVS.hlsl: 32 bytes.
struct SpriteInstance
{
  std::int32_t xPixels = 0; // top-left corner in the internal image
  std::int32_t yPixels = 0;
  std::uint32_t widthPixels = 0;
  std::uint32_t heightPixels = 0;
  std::uint32_t texelX = 0; // top-left corner in the texture
  std::uint32_t texelY = 0;
  std::uint32_t textureSlot = SOLID_COLOR_SLOT;
  std::uint32_t colorBgra = 0xFFFFFFFF; // solid colour, used only with SOLID_COLOR_SLOT
};
static_assert(sizeof(SpriteInstance) == 32, "SpriteInstance must match the HLSL structured buffer");

/// The largest whole scale at which the internal image fits a window, and where it sits, centred.
struct UpscaleLayout
{
  int scale = 1;
  int offsetXPixels = 0;
  int offsetYPixels = 0;
};

[[nodiscard]] UpscaleLayout ComputeUpscaleLayout(int _windowWidthPixels, int _windowHeightPixels) noexcept;

class SpriteRenderer
{
public:
  SpriteRenderer() = default;
  ~SpriteRenderer();
  SpriteRenderer(const SpriteRenderer&) = delete;
  SpriteRenderer& operator=(const SpriteRenderer&) = delete;

  /// _clearColorBgra is what every frame starts from. It is fixed here, at creation, because the internal image is created
  /// with it as its optimized clear value, and a clear to any other colour is the slow path.
  [[nodiscard]] bool Create(GraphicsDevice& _device, std::uint32_t _clearColorBgra, std::string& _outError);

  /// Uploads a sprite sheet and returns the slot sprites use to draw from it. Blocks until the copy is done.
  [[nodiscard]] bool LoadTexture(const DdsTexture& _texture, std::uint32_t& _outSlot, std::string& _outError);

  /// Queues a sprite for this frame. Sprites are drawn in the order they are queued: back to front.
  void Draw(const SpriteInstance& _sprite);

  /// Draws the queued sprites over the clear colour, scales the result into the swap chain and presents it.
  [[nodiscard]] bool RenderFrame(SwapChain& _swapChain, std::string& _outError);

private:
  struct FrameResources
  {
    Microsoft::WRL::ComPtr<ID3D12CommandAllocator> allocator;
    Microsoft::WRL::ComPtr<ID3D12Resource> instanceBuffer; // upload heap, persistently mapped
    SpriteInstance* mappedInstances = nullptr;
    std::uint64_t fenceValue = 0;
  };

  [[nodiscard]] bool CreateRootSignature(std::string& _outError);
  [[nodiscard]] bool CreatePipelines(std::string& _outError);
  [[nodiscard]] bool CreateInternalImage(std::string& _outError);
  [[nodiscard]] D3D12_CPU_DESCRIPTOR_HANDLE TableSlot(std::uint32_t _slot) const;

  GraphicsDevice* m_device = nullptr;
  Microsoft::WRL::ComPtr<ID3D12RootSignature> m_rootSignature;
  Microsoft::WRL::ComPtr<ID3D12PipelineState> m_spritePipeline;
  Microsoft::WRL::ComPtr<ID3D12PipelineState> m_upscalePipeline;
  Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> m_textureTable; // shader visible
  Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> m_internalTargetHeap;
  Microsoft::WRL::ComPtr<ID3D12Resource> m_internalImage;
  Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList> m_commandList;
  std::array<FrameResources, FRAMES_IN_FLIGHT> m_frames;
  std::vector<Microsoft::WRL::ComPtr<ID3D12Resource>> m_textures;
  std::vector<SpriteInstance> m_queued;
  std::array<float, 4> m_clearColor{}; // RGBA, the internal image's optimized clear value
  std::uint32_t m_tableStrideBytes = 0;
  std::uint32_t m_nextSlot = INTERNAL_IMAGE_SLOT + 1;
  std::uint32_t m_frameIndex = 0;
};

} // namespace Engine
