/*
 * DX12Renderer.cpp
 *
 * Phase 0 of the DirectX 9 -> DirectX 12 renderer migration.
 * See dx12-migration.md at the repository root.
 *
 * A self-contained validation harness: it brings up Neuron::Graphics::Core on
 * a standalone Win32 window and clears / presents each frame. It proves the
 * DX12 device, swap chain and present loop function before any game rendering
 * is ported. The game itself still renders with DirectX 9; this path is
 * reached only via the --renderer=dx12 command-line switch.
 */
#include "pch.h"
#include "DX12Renderer.h"
#include "DX12DrawLayer.h"
#include "GraphicsCore.h"

#include <cmath>

// GraphicsCore pulls in the DirectX 12 runtime; link its import libraries.
#pragma comment(lib, "d3d12.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "dxguid.lib")

using namespace Neuron::Graphics;

namespace
{
  constexpr wchar_t kWindowClass[] = L"InterstellarOutpostDX12Validation";
  constexpr int kWidth = 1280;
  constexpr int kHeight = 720;

  // True once Core has been started and has a swap chain.
  bool g_coreReady = false;

  // Draw-layer texture index for an optional "validation.dds" dropped next to
  // the working directory; -1 (and the procedural default) when absent.
  int g_validationTexture = -1;

  // Record and present one frame: clear the back buffer to a slowly cycling
  // colour so it is visually obvious that frames are being presented.
  void RenderFrame()
  {
    if (!g_coreReady)
      return;

    Core::Prepare();

    auto* commandList = Core::GetCommandList();
    const D3D12_CPU_DESCRIPTOR_HANDLE rtv = Core::GetRenderTargetView();
    const D3D12_CPU_DESCRIPTOR_HANDLE dsv = Core::GetDepthStencilView();
    commandList->OMSetRenderTargets(1, &rtv, FALSE, &dsv);

    constexpr float kTwoPi = 6.2831853f;
    const float t = static_cast<float>(GetTickCount64() % 6000ull) / 6000.0f;
    const float clearColor[4] = {
      0.5f + 0.5f * sinf(t * kTwoPi),
      0.5f + 0.5f * sinf(t * kTwoPi + kTwoPi / 3.0f),
      0.5f + 0.5f * sinf(t * kTwoPi + 2.0f * kTwoPi / 3.0f),
      1.0f
    };
    commandList->ClearRenderTargetView(rtv, clearColor, 0, nullptr);
    commandList->ClearDepthStencilView(dsv, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, nullptr);

    // Phase 1c/1d: dynamic geometry through the draw layer, a pipeline state
    // per blend mode, and a DDS-loaded texture when available.
    const int mainTexture = g_validationTexture >= 0 ? g_validationTexture : DX12DrawLayer::kDefaultTexture;
    DX12DrawLayer::BeginFrame();
    DX12DrawLayer::DrawQuad(340.0f, 160.0f, 940.0f, 560.0f, 0xFFFFFFFFu, DX12DrawLayer::BlendMode::Alpha, mainTexture);
    DX12DrawLayer::DrawQuad(120.0f, 110.0f, 380.0f, 370.0f, 0xC0FF6040u, DX12DrawLayer::BlendMode::Alpha);
    DX12DrawLayer::DrawQuad(910.0f, 360.0f, 1170.0f, 620.0f, 0x9040C0FFu, DX12DrawLayer::BlendMode::Additive);
    DX12DrawLayer::DrawRectOutline(60.0f, 60.0f, 1220.0f, 660.0f, 3.0f, 0xFFFFFF00u, DX12DrawLayer::BlendMode::Alpha);
    DX12DrawLayer::DrawLine(60.0f, 660.0f, 1220.0f, 60.0f, 2.0f, 0xFF00FF00u, DX12DrawLayer::BlendMode::Alpha);

    // The back buffer must be in PRESENT state before Core::Present().
    Core::GetGpuResourceStateTracker()->TransitionResource(Core::GetRenderTarget(), D3D12_RESOURCE_STATE_PRESENT, true);

    Core::Present();
  }

  LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
  {
    switch (msg)
    {
    case WM_SIZE:
      if (g_coreReady && wParam != SIZE_MINIMIZED)
        Core::WindowSizeChanged(LOWORD(lParam), HIWORD(lParam));
      return 0;

    case WM_KEYDOWN:
      if (wParam == VK_ESCAPE)
        DestroyWindow(hwnd);
      return 0;

    case WM_DESTROY:
      PostQuitMessage(0);
      return 0;

    default:
      return DefWindowProc(hwnd, msg, wParam, lParam);
    }
  }
}

int DX12Renderer::RunValidation(HINSTANCE hInstance, int nCmdShow)
{
  WNDCLASSEXW wc = {};
  wc.cbSize = sizeof(wc);
  wc.style = CS_HREDRAW | CS_VREDRAW;
  wc.lpfnWndProc = WndProc;
  wc.hInstance = hInstance;
  wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
  wc.lpszClassName = kWindowClass;
  if (!RegisterClassExW(&wc))
    return 1;

  RECT rc = {0, 0, kWidth, kHeight};
  AdjustWindowRect(&rc, WS_OVERLAPPEDWINDOW, FALSE);

  HWND hwnd = CreateWindowExW(0, kWindowClass, L"InterstellarOutpost - DirectX 12 validation (Phase 0)", WS_OVERLAPPEDWINDOW,
                              CW_USEDEFAULT, CW_USEDEFAULT, rc.right - rc.left, rc.bottom - rc.top, nullptr, nullptr, hInstance, nullptr);
  if (!hwnd)
  {
    UnregisterClassW(kWindowClass, hInstance);
    return 1;
  }

  try
  {
    // Defaults: B8G8R8A8 back buffer, D32 depth, 2 buffers, feature level 12.0
    // minimum, SDR, no tearing -- matches the DX9 renderer (O1 / O4).
    Core::Startup();
    Core::SetWindow(hwnd, kWidth, kHeight);
    g_coreReady = true;
    DX12DrawLayer::Initialize();
    g_validationTexture = DX12DrawLayer::LoadTexture(L"validation.dds");
  }
  catch (const winrt::hresult_error& e)
  {
    MessageBoxW(hwnd, e.message().c_str(), L"DirectX 12 startup failed", MB_OK | MB_ICONERROR);
    DestroyWindow(hwnd);
    UnregisterClassW(kWindowClass, hInstance);
    return 1;
  }
  catch (const std::exception& e)
  {
    MessageBoxA(hwnd, e.what(), "DirectX 12 startup failed", MB_OK | MB_ICONERROR);
    DestroyWindow(hwnd);
    UnregisterClassW(kWindowClass, hInstance);
    return 1;
  }

  ShowWindow(hwnd, nCmdShow);

  MSG msg = {};
  while (msg.message != WM_QUIT)
  {
    if (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE))
    {
      TranslateMessage(&msg);
      DispatchMessage(&msg);
    }
    else
    {
      RenderFrame();
    }
  }

  g_coreReady = false;
  DX12DrawLayer::Shutdown();
  Core::Shutdown();
  UnregisterClassW(kWindowClass, hInstance);

  return static_cast<int>(msg.wParam);
}
