#include "pch.h"

#include "SwapChain.h"

#include "GraphicsDevice.h"

using Microsoft::WRL::ComPtr;

namespace Engine
{

bool SwapChain::Create(GraphicsDevice& _device, HWND _window, std::uint32_t _widthPixels, std::uint32_t _heightPixels,
                       std::string& _outError)
{
  m_device = &_device;
  m_widthPixels = _widthPixels;
  m_heightPixels = _heightPixels;

  DXGI_SWAP_CHAIN_DESC1 desc{};
  desc.Width = _widthPixels;
  desc.Height = _heightPixels;
  desc.Format = BACK_BUFFER_FORMAT;
  desc.SampleDesc.Count = 1;
  desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
  desc.BufferCount = BACK_BUFFER_COUNT;
  desc.Scaling = DXGI_SCALING_NONE; // never let the compositor stretch the image: that would filter the pixels
  desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
  desc.AlphaMode = DXGI_ALPHA_MODE_IGNORE;

  ComPtr<IDXGISwapChain1> swapChain1;
  HRESULT result = _device.Factory()->CreateSwapChainForHwnd(_device.Queue(), _window, &desc, nullptr, nullptr, &swapChain1);
  if (FAILED(result))
  {
    _outError = "CreateSwapChainForHwnd failed: " + HresultText(result);
    return false;
  }
  // F11 is the fullscreen toggle (borderless); DXGI's own Alt+Enter would switch to exclusive mode behind its back.
  _device.Factory()->MakeWindowAssociation(_window, DXGI_MWA_NO_ALT_ENTER);
  result = swapChain1.As(&m_swapChain);
  if (FAILED(result))
  {
    _outError = "IDXGISwapChain3 is not available: " + HresultText(result);
    return false;
  }

  D3D12_DESCRIPTOR_HEAP_DESC heapDesc{};
  heapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
  heapDesc.NumDescriptors = BACK_BUFFER_COUNT;
  result = _device.Device()->CreateDescriptorHeap(&heapDesc, IID_PPV_ARGS(&m_viewHeap));
  if (FAILED(result))
  {
    _outError = "CreateDescriptorHeap (RTV) failed: " + HresultText(result);
    return false;
  }
  m_viewStrideBytes = _device.Device()->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
  return CreateViews(_outError);
}

bool SwapChain::Resize(std::uint32_t _widthPixels, std::uint32_t _heightPixels, std::string& _outError)
{
  for (ComPtr<ID3D12Resource>& buffer : m_buffers)
  {
    buffer.Reset();
  }
  const HRESULT result = m_swapChain->ResizeBuffers(BACK_BUFFER_COUNT, _widthPixels, _heightPixels, BACK_BUFFER_FORMAT, 0);
  if (FAILED(result))
  {
    _outError = "ResizeBuffers failed: " + HresultText(result);
    return false;
  }
  m_widthPixels = _widthPixels;
  m_heightPixels = _heightPixels;
  return CreateViews(_outError);
}

bool SwapChain::CreateViews(std::string& _outError)
{
  D3D12_CPU_DESCRIPTOR_HANDLE view = m_viewHeap->GetCPUDescriptorHandleForHeapStart();
  for (std::uint32_t index = 0; index < BACK_BUFFER_COUNT; ++index)
  {
    const HRESULT result = m_swapChain->GetBuffer(index, IID_PPV_ARGS(&m_buffers[index]));
    if (FAILED(result))
    {
      _outError = "GetBuffer failed: " + HresultText(result);
      return false;
    }
    m_device->Device()->CreateRenderTargetView(m_buffers[index].Get(), nullptr, view);
    view.ptr += m_viewStrideBytes;
  }
  return true;
}

ID3D12Resource* SwapChain::CurrentBackBuffer() const
{
  return m_buffers[m_swapChain->GetCurrentBackBufferIndex()].Get();
}

D3D12_CPU_DESCRIPTOR_HANDLE SwapChain::CurrentRenderTargetView() const
{
  D3D12_CPU_DESCRIPTOR_HANDLE view = m_viewHeap->GetCPUDescriptorHandleForHeapStart();
  view.ptr += static_cast<SIZE_T>(m_swapChain->GetCurrentBackBufferIndex()) * m_viewStrideBytes;
  return view;
}

HRESULT SwapChain::Present()
{
  return m_swapChain->Present(1, 0);
}

} // namespace Engine
