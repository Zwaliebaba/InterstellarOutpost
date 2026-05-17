#pragma once

/*
 * DX12DrawLayer.h
 *
 * Phase 1 of the DirectX 9 -> DirectX 12 renderer migration.
 * See dx12-migration.md at the repository root.
 *
 * A minimal immediate-mode 2D draw layer on Neuron::Graphics::Core: it owns the
 * UI root signature, one pipeline state per blend mode, a per-frame dynamic
 * vertex buffer and a small texture registry (a procedural default plus any
 * loaded DDS files). Submit quads in screen-pixel space between BeginFrame()
 * and Core::Present().
 */

#include <cstdint>
#include <string>

namespace DX12DrawLayer
{
  enum class BlendMode
  {
    Opaque,   // src 1,    dst 0
    Alpha,    // src srcA, dst 1-srcA
    Additive, // src 1,    dst 1
  };

  // Texture index 0 is always the built-in procedural checkerboard.
  constexpr int kDefaultTexture = 0;

  /*
   * Create the root signature, per-blend-mode pipeline states, per-frame
   * buffers and the default texture. Call once, after Neuron::Graphics::Core
   * is started. Returns false only if the device is unavailable;
   * resource-creation failures throw (winrt::hresult_error).
   */
  bool Initialize();

  /*
   * Release all draw-layer resources. Call before Core::Shutdown() so the
   * D3D objects are gone before Core reports live objects.
   */
  void Shutdown();

  /*
   * Load a DDS file (legacy header; BC-compressed or uncompressed, with mips)
   * into a texture and return its registry index for DrawQuad. Returns -1 on
   * failure. Repeated loads of the same path return the cached index. Call
   * outside a BeginFrame()/Present() pair (e.g. at load time) -- it uses
   * Core's command list to upload.
   */
  int LoadTexture(const std::wstring& path);

  /*
   * Begin a frame's 2D submission: selects this frame's dynamic buffers and
   * refreshes the pixel-to-clip transform. Call after Core::Prepare().
   */
  void BeginFrame();

  /*
   * Append a textured quad (screen-pixel coordinates, ARGB colour) to the
   * current frame. textureIndex selects a registry entry (kDefaultTexture or
   * a LoadTexture() result); an out-of-range index falls back to the default.
   * Call between BeginFrame() and Core::Present().
   */
  void DrawQuad(float left, float top, float right, float bottom, uint32_t color, BlendMode blend,
                int textureIndex = kDefaultTexture);

  /*
   * Append a textured quad sampling the sub-rectangle (u0,v0)-(u1,v1) of the
   * texture -- the basis for drawing images and text glyphs. DrawQuad is the
   * (0,0)-(1,1) special case. Call between BeginFrame() and Core::Present().
   */
  void DrawTexturedQuad(float left, float top, float right, float bottom, float u0, float v0, float u1, float v1,
                        uint32_t color, BlendMode blend, int textureIndex = kDefaultTexture);

  /*
   * Append a line of the given thickness between two screen-pixel endpoints,
   * drawn with the default (white) texture. Call between BeginFrame() and
   * Core::Present().
   */
  void DrawLine(float x0, float y0, float x1, float y1, float thickness, uint32_t color, BlendMode blend);

  /*
   * Append a rectangle outline (screen-pixel coordinates, given edge
   * thickness). Call between BeginFrame() and Core::Present().
   */
  void DrawRectOutline(float left, float top, float right, float bottom, float thickness, uint32_t color,
                       BlendMode blend);
}
