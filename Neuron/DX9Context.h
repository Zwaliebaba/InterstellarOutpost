/*
 * DX9Context.h
 *
 * DirectX 9 device and state management interface.
 * This consolidates device-level operations from Screen.cpp and D3drender.cpp.
 *
 * Part of the PIE/DX9 simplification effort - Phase 3: Consolidation
 *
 * In Phase 2+, this will absorb the implementations from:
 *   - Screen.cpp (device creation, present)
 *   - d3dmode.cpp (mode detection)
 *   - Parts of D3drender.cpp (state management)
 */
#pragma once

#include <d3d9.h>
#include "RenderTypes.h"
#include "pieState.h"  // For TRANSLUCENCY_MODE enum

namespace DX9Context
{
    //-------------------------------------------------------------------------
    // Device Lifecycle
    //-------------------------------------------------------------------------

    /*
     * Check if the DX9 context is initialized and device is valid.
     *
     * @return  TRUE if device is available for rendering
     */
    BOOL IsInitialized();

    /*
     * Get the Direct3D9 object.
     *
     * @return  IDirect3D9 pointer, or nullptr if not initialized
     */
    IDirect3D9* GetD3D();

    /*
     * Get the Direct3D9 device.
     *
     * @return  IDirect3DDevice9 pointer, or nullptr if not initialized
     */
    IDirect3DDevice9* GetDevice();

    /*
     * Get the back buffer surface.
     *
     * @return  IDirect3DSurface9 pointer to the back buffer
     */
    IDirect3DSurface9* GetBackBuffer();

    //-------------------------------------------------------------------------
    // Device State
    //-------------------------------------------------------------------------

    /*
     * Check the device cooperative level and handle lost devices.
     *
     * @param bHasFocus     TRUE if the application window has focus
     */
    void CheckCooperativeLevel(BOOL bHasFocus);

    /*
     * Re-initialize the device after a lost device event.
     */
    void ReInitDevice();

    //-------------------------------------------------------------------------
    // Render States (Low-level)
    //-------------------------------------------------------------------------

    /*
     * Set depth buffer write enable.
     *
     * @param enable    TRUE to enable depth writes
     */
    void SetDepthWrite(BOOL enable);

    /*
     * Set depth comparison function.
     *
     * @param cmpFunc   D3DCMPFUNC comparison function
     */
    void SetDepthCompare(D3DCMPFUNC cmpFunc);

    /*
     * Set translucency/blend mode.
     *
     * @param transMode     Translucency mode (maps to D3D blend states)
     */
    void SetTranslucencyMode(TRANSLUCENCY_MODE transMode);

    /*
     * Enable or disable color keying (alpha test for transparent textures).
     *
     * @param enable    TRUE to enable color keying
     */
    void SetColorKeying(BOOL enable);

    /*
     * Enable or disable fog.
     *
     * @param enable    TRUE to enable fog rendering
     */
    void SetFogEnable(BOOL enable);

    /*
     * Set the fog color.
     *
     * @param color     Fog color in ARGB format
     */
    void SetFogColor(uint32_t color);

    /*
     * Set fog range parameters.
     *
     * @param start     Fog start distance
     * @param end       Fog end distance
     */
    void SetFogRange(float start, float end);

    //-------------------------------------------------------------------------
    // Texture States
    //-------------------------------------------------------------------------

    /*
     * Bind a texture to the device.
     *
     * @param texture   IDirect3DTexture9 pointer, or nullptr to unbind
     */
    void SetTexture(IDirect3DTexture9* texture);

    /*
     * Set texture filtering mode.
     *
     * @param bilinear  TRUE for bilinear filtering, FALSE for point/nearest
     */
    void SetTextureFilter(BOOL bilinear);

    //-------------------------------------------------------------------------
    // Drawing
    //-------------------------------------------------------------------------

    /*
     * Begin a rendering scene.
     * Clears the Z-buffer and calls BeginScene.
     */
    void BeginScene();

    /*
     * End the rendering scene.
     * Calls EndScene on the device.
     */
    void EndScene();

    /*
     * Present the back buffer to the screen.
     *
     * @param clear     TRUE to clear the back buffer after present
     */
    void Present(BOOL clear);

    /*
     * Draw primitives using the current state.
     *
     * @param numVerts  Number of vertices
     * @param vertices  Array of RenderVertex structures
     */
    void DrawPrimitive(int numVerts, const RenderVertex* vertices);

    //-------------------------------------------------------------------------
    // Queries
    //-------------------------------------------------------------------------

    /*
     * Get the back buffer format.
     *
     * @return  D3DFORMAT of the back buffer
     */
    D3DFORMAT GetBackBufferFormat();

    /*
     * Get the depth buffer format.
     *
     * @return  D3DFORMAT of the depth buffer
     */
    D3DFORMAT GetDepthFormat();

    /*
     * Get device capabilities.
     *
     * @param caps  Output D3DCAPS9 structure
     */
    void GetDeviceCaps(D3DCAPS9* caps);

    //-------------------------------------------------------------------------
    // Mode Initialization (consolidated from D3dmode.cpp)
    //-------------------------------------------------------------------------

    /*
     * Initialize the D3D rendering mode.
     * Sets up the render surface and initializes D3D.
     *
     * @return  TRUE on success
     */
    BOOL InitializeMode();

    /*
     * Shutdown the D3D rendering mode.
     */
    void ShutdownMode();

    /*
     * Begin rendering a frame.
     * Handles mode changes and calls BeginScene.
     */
    void BeginRender();

    /*
     * End rendering a frame.
     * Calls EndScene.
     */
    void EndRender();

} // namespace DX9Context
