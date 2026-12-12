// The Direct3D 12 device, its direct queue and the fence that paces the CPU against the GPU (ADR-002).
#pragma once

#include "WindowsHeaders.h"

#include <d3d12.h>
#include <dxgi1_6.h>
#include <wrl/client.h>

#include <cstdint>
#include <string>

namespace Engine
{

class GraphicsDevice
{
public:
  GraphicsDevice() = default;
  ~GraphicsDevice();
  GraphicsDevice(const GraphicsDevice&) = delete;
  GraphicsDevice& operator=(const GraphicsDevice&) = delete;

  /// Picks the high-performance hardware adapter with feature level 11_0 and Shader Model 6.0, else fails with a reason.
  [[nodiscard]] bool Create(std::string& _outError);

  [[nodiscard]] ID3D12Device* Device() const noexcept
  {
    return m_device.Get();
  }
  [[nodiscard]] ID3D12CommandQueue* Queue() const noexcept
  {
    return m_queue.Get();
  }
  [[nodiscard]] IDXGIFactory4* Factory() const noexcept
  {
    return m_factory.Get();
  }

  /// Signals the queue and returns the value the fence will reach when the GPU gets there.
  [[nodiscard]] std::uint64_t Signal();

  /// Blocks until the GPU has passed _fenceValue.
  void WaitFor(std::uint64_t _fenceValue);

  /// Blocks until the GPU has finished everything submitted so far.
  void WaitForIdle();

private:
  Microsoft::WRL::ComPtr<IDXGIFactory4> m_factory;
  Microsoft::WRL::ComPtr<ID3D12Device> m_device;
  Microsoft::WRL::ComPtr<ID3D12CommandQueue> m_queue;
  Microsoft::WRL::ComPtr<ID3D12Fence> m_fence;
  HANDLE m_fenceEvent = nullptr;
  std::uint64_t m_lastSignaled = 0;
};

/// "0x887A0005" and the like, for error messages.
[[nodiscard]] std::string HresultText(HRESULT _result);

} // namespace Engine
