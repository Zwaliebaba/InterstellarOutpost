// The window's flip-model swap chain and the render target views of its back buffers.
#pragma once

#include "WindowsHeaders.h"

#include <d3d12.h>
#include <dxgi1_6.h>
#include <wrl/client.h>

#include <array>
#include <cstdint>
#include <string>

namespace Neuron
{

class GraphicsDevice;

inline constexpr std::uint32_t BACK_BUFFER_COUNT = 2;
inline constexpr DXGI_FORMAT BACK_BUFFER_FORMAT = DXGI_FORMAT_B8G8R8A8_UNORM;

class SwapChain
{
public:
  [[nodiscard]] bool Create(GraphicsDevice& _device, HWND _window, std::uint32_t _widthPixels, std::uint32_t _heightPixels,
                            std::string& _outError);

  /// The GPU must be idle: every back buffer reference is released first.
  [[nodiscard]] bool Resize(std::uint32_t _widthPixels, std::uint32_t _heightPixels, std::string& _outError);

  [[nodiscard]] ID3D12Resource* CurrentBackBuffer() const;
  [[nodiscard]] D3D12_CPU_DESCRIPTOR_HANDLE CurrentRenderTargetView() const;
  [[nodiscard]] std::uint32_t WidthPixels() const noexcept
  {
    return m_widthPixels;
  }
  [[nodiscard]] std::uint32_t HeightPixels() const noexcept
  {
    return m_heightPixels;
  }

  /// Presents with vsync. Returns the DXGI result so the caller can tell device removal from success.
  [[nodiscard]] HRESULT Present();

private:
  [[nodiscard]] bool CreateViews(std::string& _outError);

  GraphicsDevice* m_device = nullptr;
  Microsoft::WRL::ComPtr<IDXGISwapChain3> m_swapChain;
  Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> m_viewHeap;
  std::array<Microsoft::WRL::ComPtr<ID3D12Resource>, BACK_BUFFER_COUNT> m_buffers;
  std::uint32_t m_viewStrideBytes = 0;
  std::uint32_t m_widthPixels = 0;
  std::uint32_t m_heightPixels = 0;
};

} // namespace Neuron
