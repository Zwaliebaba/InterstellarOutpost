/*
 * DX12Renderer.cpp
 *
 * DX12 migration validation harness. See dx12-migration.md.
 *
 * Opens a standalone Win32 window and drives the game's display path
 * (screenInitialize / screenFlip / screenShutDown) with the renderer mode set
 * to DX12, so the Screen.cpp + Renderer-facade + DX12DrawLayer chain is
 * exercised exactly as the game will use it. Reached only via the
 * --renderer=dx12 command-line switch; the game itself still renders DX9.
 */
#include "pch.h"
#include "DX12Renderer.h"
#include "DX12DrawLayer.h"
#include "FrameInt.h"
#include "GraphicsCore.h"
#include "Renderer.h"
#include "Screen.h"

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

  // True once the display path has been initialised.
  bool g_ready = false;

  // Draw-layer texture index for an optional "validation.dds" in the working
  // directory; -1 (and the procedural default) when absent.
  int g_validationTexture = -1;

  // Submit one frame's 2D content. The command list, render target and draw
  // layer frame were opened by screenInitialize / the previous screenFlip;
  // screenFlip() then presents this frame and opens the next.
  void RenderFrame()
  {
    if (!g_ready)
      return;

    const int mainTexture = g_validationTexture >= 0 ? g_validationTexture : DX12DrawLayer::kDefaultTexture;

    // Textured quads go straight to the draw layer; the colour 2D primitives
    // go through the Renderer facade (DX12-routed). The second quad samples a
    // sub-rectangle of the texture, exercising DrawTexturedQuad.
    DX12DrawLayer::DrawQuad(340.0f, 160.0f, 940.0f, 560.0f, 0xFFFFFFFFu, DX12DrawLayer::BlendMode::Alpha, mainTexture);
    DX12DrawLayer::DrawTexturedQuad(910.0f, 360.0f, 1170.0f, 620.0f, 0.25f, 0.25f, 0.75f, 0.75f, 0xFFFFFFFFu,
                                    DX12DrawLayer::BlendMode::Alpha, mainTexture);
    Renderer::DrawFilledBox(120, 110, 380, 370, 0xC0FF6040u);
    Renderer::DrawTransBox(440, 600, 840, 690);
    Renderer::DrawBox(60, 60, 1220, 660, 0xFFFFFF00u);
    Renderer::DrawLine(60, 660, 1220, 60, 0xFF00FF00u);

    screenFlip(true); // present this frame, open the next
  }

  LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
  {
    switch (msg)
    {
    case WM_SIZE:
      if (g_ready && wParam != SIZE_MINIMIZED)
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

  HWND hwnd = CreateWindowExW(0, kWindowClass, L"InterstellarOutpost - DirectX 12 validation", WS_OVERLAPPEDWINDOW,
                              CW_USEDEFAULT, CW_USEDEFAULT, rc.right - rc.left, rc.bottom - rc.top, nullptr, nullptr, hInstance, nullptr);
  if (!hwnd)
  {
    UnregisterClassW(kWindowClass, hInstance);
    return 1;
  }

  // Drive the game's display path in DX12 mode. screenInitialize brings up
  // GraphicsCore + DX12DrawLayer and opens the first frame.
  Renderer::SetRenderMode(Renderer::RenderMode::DX12);
  if (!screenInitialize(kWidth, kHeight, 32, false, false, false, hwnd))
  {
    DestroyWindow(hwnd);
    UnregisterClassW(kWindowClass, hInstance);
    return 1;
  }
  g_ready = true;
  g_validationTexture = DX12DrawLayer::LoadTexture(L"validation.dds");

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

  g_ready = false;
  screenShutDown();
  UnregisterClassW(kWindowClass, hInstance);

  return static_cast<int>(msg.wParam);
}
