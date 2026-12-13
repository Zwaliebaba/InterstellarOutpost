// The pixel-art renderer (ADR-002, ADR-009): sprites drawn 1:1 into an internal image the size of the view, then shown
// at the zoom's scale, which fills the window; then the overlay, drawn straight into the window (ADR-021).
#pragma once

#include "WindowsHeaders.h"

#include "ColorRamp.h"
#include "IsoProjection.h"
#include "OverlayBatch.h"
#include "ViewLayout.h"

#include <d3d12.h>
#include <dxgi1_6.h>
#include <wrl/client.h>

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace Neuron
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
inline constexpr std::uint32_t MAX_OVERLAYS_PER_FRAME = 8192;

/// The ramp constants as SpritesPS.hlsl reads them: the source ramp in one uint4, then MAX_REPLACEMENT_RAMPS uint4s of steps.
inline constexpr std::uint32_t RAMP_CONSTANT_WORDS = RAMP_STEPS * (1 + MAX_REPLACEMENT_RAMPS);

/// One sprite as the GPU reads it. Laid out exactly as SpriteInstance in SpritesVS.hlsl: 36 bytes, the last three of them
/// padding that the shader never reads.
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
  std::uint8_t rampIndex = 0;           // 0 draws the sprite as baked; 1 to N the Nth replacement of SetColorRamps (ADR-018)
};
static_assert(sizeof(SpriteInstance) == 36, "SpriteInstance must match the HLSL structured buffer");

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

  /// Sizes the internal image for a window, big enough for the view at _furthestZoom, and must be called before the first
  /// frame and whenever the swap chain is resized. Waits for the GPU only when the image changes size. The current zoom
  /// is kept, held to the new range.
  [[nodiscard]] bool Resize(int _windowWidthPixels, int _windowHeightPixels, float _furthestZoom, std::string& _outError);

  /// Sets this frame's zoom, held between the furthest zoom given to Resize and 1.0. The image is not recreated: the view
  /// is drawn into its top-left corner.
  void SetZoom(float _zoom) noexcept;

  /// The current layout: the view is what a scene has to fill this frame.
  [[nodiscard]] const ViewLayout& Layout() const noexcept
  {
    return m_layout;
  }

  /// Uploads a sprite sheet and returns the slot sprites use to draw from it. Blocks until the copy is done.
  [[nodiscard]] bool LoadTexture(const DdsTexture& _texture, std::uint32_t& _outSlot, std::string& _outError);

  /// Uploads B8G8R8A8_UNORM texels, rows packed with no padding, such as a glyph atlas, into a new slot.
  [[nodiscard]] bool LoadTexture(std::uint32_t _widthPixels, std::uint32_t _heightPixels, std::span<const std::byte> _bgraPixels,
                                 std::uint32_t& _outSlot, std::string& _outError);

  /// Puts new texels, of any size, in a slot LoadTexture gave. Waits for the GPU, which may still be reading the old ones:
  /// for a change as rare as a new glyph atlas after a resize, not for every frame.
  [[nodiscard]] bool ReplaceTexture(std::uint32_t _slot, std::uint32_t _widthPixels, std::uint32_t _heightPixels,
                                    std::span<const std::byte> _bgraPixels, std::string& _outError);

  /// Gives the colours a sprite's rampIndex swaps: every texel exactly on a step of _source is drawn as the same step of
  /// replacement rampIndex - 1. At most MAX_REPLACEMENT_RAMPS replacements are kept; a sprite whose rampIndex names none
  /// is drawn as baked. May be called at any time: the next frame uses it.
  void SetColorRamps(const ColorRamp& _source, std::span<const ColorRamp> _replacements) noexcept;

  /// Queues a sprite for this frame. Sprites are drawn in the order they are queued: back to front.
  void Draw(const SpriteInstance& _sprite);

  /// Queues overlay rectangles for this frame, drawn in the order they are queued, over the scaled view.
  void DrawOverlays(std::span<const OverlayInstance> _overlays);

  /// Draws the queued sprites over the clear colour, scales the result into the swap chain, draws the overlay over it and
  /// presents it.
  [[nodiscard]] bool RenderFrame(SwapChain& _swapChain, std::string& _outError);

private:
  struct FrameResources
  {
    Microsoft::WRL::ComPtr<ID3D12CommandAllocator> allocator;
    Microsoft::WRL::ComPtr<ID3D12Resource> instanceBuffer; // upload heap, persistently mapped
    SpriteInstance* mappedInstances = nullptr;
    Microsoft::WRL::ComPtr<ID3D12Resource> overlayBuffer; // upload heap, persistently mapped
    OverlayInstance* mappedOverlays = nullptr;
    Microsoft::WRL::ComPtr<ID3D12Resource> rampBuffer; // upload heap, persistently mapped: RAMP_CONSTANT_WORDS values
    std::uint32_t* mappedRamps = nullptr;
    std::uint64_t fenceValue = 0;
  };

  [[nodiscard]] bool CreateRootSignature(std::string& _outError);
  [[nodiscard]] bool CreatePipelines(std::string& _outError);
  [[nodiscard]] bool CreateInternalImage(PixelSize _viewPixels, std::string& _outError);
  [[nodiscard]] D3D12_CPU_DESCRIPTOR_HANDLE TableSlot(std::uint32_t _slot) const;

  /// Creates a texture holding _bgraPixels and its view in table slot _slot. Blocks until the copy is done.
  [[nodiscard]] bool UploadTexture(std::uint32_t _widthPixels, std::uint32_t _heightPixels, std::span<const std::byte> _bgraPixels,
                                   std::uint32_t _slot, Microsoft::WRL::ComPtr<ID3D12Resource>& _outTexture, std::string& _outError);

  GraphicsDevice* m_device = nullptr;
  Microsoft::WRL::ComPtr<ID3D12RootSignature> m_rootSignature;
  Microsoft::WRL::ComPtr<ID3D12PipelineState> m_spritePipeline;
  Microsoft::WRL::ComPtr<ID3D12PipelineState> m_upscalePipeline;
  Microsoft::WRL::ComPtr<ID3D12PipelineState> m_overlayPipeline;
  Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> m_textureTable; // shader visible
  Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> m_internalTargetHeap;
  Microsoft::WRL::ComPtr<ID3D12Resource> m_internalImage;
  Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList> m_commandList;
  std::array<FrameResources, FRAMES_IN_FLIGHT> m_frames;
  std::vector<Microsoft::WRL::ComPtr<ID3D12Resource>> m_textures; // slot N is m_textures[N - 1]
  std::vector<SpriteInstance> m_queued;
  std::vector<OverlayInstance> m_queuedOverlays;
  std::array<std::uint32_t, RAMP_CONSTANT_WORDS> m_rampConstants{}; // as RampConstants in SpritesPS.hlsl
  std::uint32_t m_replacementCount = 0;
  std::array<float, 4> m_clearColor{}; // RGBA, the internal image's optimized clear value
  ViewLayout m_layout;
  PixelSize m_imagePixels; // the internal image, sized for the furthest zoom
  float m_furthestZoom = 1.0f;
  std::uint32_t m_tableStrideBytes = 0;
  std::uint32_t m_nextSlot = INTERNAL_IMAGE_SLOT + 1;
  std::uint32_t m_frameIndex = 0;
};

} // namespace Neuron
