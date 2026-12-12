#include "pch.h"

#include "GraphicsDevice.h"

#include <cstdio>

using Microsoft::WRL::ComPtr;

namespace Neuron
{

std::string HresultText(HRESULT _result)
{
  char text[16] = {};
  std::snprintf(text, sizeof(text), "0x%08X", static_cast<unsigned int>(_result));
  return text;
}

GraphicsDevice::~GraphicsDevice()
{
  if (m_queue != nullptr && m_fence != nullptr)
  {
    WaitForIdle();
  }
  if (m_fenceEvent != nullptr)
  {
    CloseHandle(m_fenceEvent);
  }
}

bool GraphicsDevice::Create(std::string& _outError)
{
  UINT factoryFlags = 0;
#if defined(_DEBUG)
  // The debug layer is an optional Windows feature ("Graphics Tools"); the game runs without it.
  ComPtr<ID3D12Debug> debug;
  if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&debug))))
  {
    debug->EnableDebugLayer();
    factoryFlags = DXGI_CREATE_FACTORY_DEBUG;
  }
#endif
  HRESULT result = CreateDXGIFactory2(factoryFlags, IID_PPV_ARGS(&m_factory));
  if (FAILED(result) && factoryFlags != 0)
  {
    result = CreateDXGIFactory2(0, IID_PPV_ARGS(&m_factory));
  }
  if (FAILED(result))
  {
    _outError = "CreateDXGIFactory2 failed: " + HresultText(result);
    return false;
  }

  ComPtr<IDXGIFactory6> factory6;
  if (SUCCEEDED(m_factory.As(&factory6)))
  {
    ComPtr<IDXGIAdapter1> adapter;
    for (UINT index = 0;
         factory6->EnumAdapterByGpuPreference(index, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(&adapter)) != DXGI_ERROR_NOT_FOUND;
         ++index)
    {
      DXGI_ADAPTER_DESC1 desc{};
      adapter->GetDesc1(&desc);
      if ((desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) != 0)
      {
        continue;
      }
      if (SUCCEEDED(D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&m_device))))
      {
        break;
      }
    }
  }
  if (m_device == nullptr)
  {
    ComPtr<IDXGIAdapter1> adapter;
    for (UINT index = 0; m_factory->EnumAdapters1(index, &adapter) != DXGI_ERROR_NOT_FOUND; ++index)
    {
      DXGI_ADAPTER_DESC1 desc{};
      adapter->GetDesc1(&desc);
      if ((desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) == 0 &&
          SUCCEEDED(D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&m_device))))
      {
        break;
      }
    }
  }
  if (m_device == nullptr)
  {
    _outError = "No graphics adapter supports Direct3D 12 at feature level 11_0.";
    return false;
  }

  D3D12_FEATURE_DATA_SHADER_MODEL shaderModel{D3D_SHADER_MODEL_6_0};
  if (FAILED(m_device->CheckFeatureSupport(D3D12_FEATURE_SHADER_MODEL, &shaderModel, sizeof(shaderModel))) ||
      shaderModel.HighestShaderModel < D3D_SHADER_MODEL_6_0)
  {
    _outError = "The graphics driver does not support Shader Model 6.0. Updating the driver may fix this.";
    return false;
  }

  D3D12_COMMAND_QUEUE_DESC queueDesc{};
  queueDesc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
  result = m_device->CreateCommandQueue(&queueDesc, IID_PPV_ARGS(&m_queue));
  if (FAILED(result))
  {
    _outError = "CreateCommandQueue failed: " + HresultText(result);
    return false;
  }
  result = m_device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&m_fence));
  if (FAILED(result))
  {
    _outError = "CreateFence failed: " + HresultText(result);
    return false;
  }
  m_fenceEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
  if (m_fenceEvent == nullptr)
  {
    _outError = "CreateEvent failed";
    return false;
  }
  return true;
}

std::uint64_t GraphicsDevice::Signal()
{
  ++m_lastSignaled;
  m_queue->Signal(m_fence.Get(), m_lastSignaled);
  return m_lastSignaled;
}

void GraphicsDevice::WaitFor(std::uint64_t _fenceValue)
{
  if (m_fence->GetCompletedValue() >= _fenceValue)
  {
    return;
  }
  if (SUCCEEDED(m_fence->SetEventOnCompletion(_fenceValue, m_fenceEvent)))
  {
    WaitForSingleObject(m_fenceEvent, INFINITE);
  }
}

void GraphicsDevice::WaitForIdle()
{
  WaitFor(Signal());
}

} // namespace Neuron
