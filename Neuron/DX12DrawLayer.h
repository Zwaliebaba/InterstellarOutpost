#pragma once

/*
 * DX12DrawLayer.h
 *
 * Phase 1b of the DirectX 9 -> DirectX 12 renderer migration.
 * See dx12-migration.md at the repository root.
 *
 * A minimal 2D draw layer built on Neuron::Graphics::Core: it owns the UI
 * root signature, pipeline state, vertex/constant buffers and a texture, and
 * can record a textured quad. This is the Phase 1 checkpoint ("draw one
 * textured quad through the new layer") and the seed of the real 2D renderer.
 */

namespace DX12DrawLayer
{
  /*
   * Create the root signature, UI pipeline state, vertex/constant buffers and
   * a procedural texture. Call once, after Neuron::Graphics::Core is started.
   * Returns false only if the device is unavailable; resource-creation
   * failures throw (winrt::hresult_error), matching GraphicsCore.
   */
  bool Initialize();

  /*
   * Release all draw-layer resources. Call before Core::Shutdown().
   */
  void Shutdown();

  /*
   * Record a single textured quad into Core's command list. Must be called
   * between Core::Prepare() and Core::Present(), with the render target bound.
   */
  void DrawTexturedQuad();
}
