#pragma once

/*
 * DX12DrawLayer.h
 *
 * Phase 1 of the DirectX 9 -> DirectX 12 renderer migration.
 * See dx12-migration.md at the repository root.
 *
 * A minimal immediate-mode 2D draw layer on Neuron::Graphics::Core: it owns the
 * UI root signature, one pipeline state per blend mode, a per-frame dynamic
 * vertex buffer and a texture. Submit quads in screen-pixel space between
 * BeginFrame() and Core::Present().
 */

#include <cstdint>

namespace DX12DrawLayer
{
  enum class BlendMode
  {
    Opaque,   // src 1,    dst 0
    Alpha,    // src srcA, dst 1-srcA
    Additive, // src 1,    dst 1
  };

  /*
   * Create the root signature, per-blend-mode pipeline states, per-frame
   * buffers and the (currently procedural) texture. Call once, after
   * Neuron::Graphics::Core is started. Returns false only if the device is
   * unavailable; resource-creation failures throw (winrt::hresult_error).
   */
  bool Initialize();

  /*
   * Release all draw-layer resources. Call before Core::Shutdown() so the
   * D3D objects are gone before Core reports live objects.
   */
  void Shutdown();

  /*
   * Begin a frame's 2D submission: selects this frame's dynamic buffers and
   * refreshes the pixel-to-clip transform. Call after Core::Prepare().
   */
  void BeginFrame();

  /*
   * Append a textured quad (screen-pixel coordinates, ARGB colour) to the
   * current frame. Call between BeginFrame() and Core::Present().
   */
  void DrawQuad(float left, float top, float right, float bottom, uint32_t color, BlendMode blend);
}
