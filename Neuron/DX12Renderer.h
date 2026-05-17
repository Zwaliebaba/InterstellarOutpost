#pragma once

/*
 * DX12Renderer.h
 *
 * Phase 0 of the DirectX 9 -> DirectX 12 renderer migration.
 * See dx12-migration.md at the repository root.
 */

#include <windows.h>

namespace DX12Renderer
{
  /*
   * Standalone DirectX 12 validation harness.
   *
   * Brings up Neuron::Graphics::Core on its own Win32 window and clears /
   * presents a frame each loop iteration until the window is closed. This
   * proves the DX12 device, swap chain and present loop work before any game
   * rendering is ported. It does not render the game.
   *
   * Reached only via the --renderer=dx12 command-line switch; the game itself
   * still renders with DirectX 9.
   *
   * Returns the process exit code.
   */
  int RunValidation(HINSTANCE hInstance, int nCmdShow);
}
