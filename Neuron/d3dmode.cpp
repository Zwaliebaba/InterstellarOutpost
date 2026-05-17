/*
 * d3dmode.cpp
 *
 * PIE-mode bridge functions that forward into Renderer.
 */
#include "pch.h"
#include "d3dmode.h"
#include "Renderer.h"
#include "DX9Backend.h"
#include "d3drender.h"

/*
 * _mode_D3D
 *
 * Returns TRUE if DX9 rendering is active and ready.
 */
iBool _mode_D3D(void)
{
    DX9Backend* backend = Renderer::GetDX9Backend();
    return (backend && backend->GetDevice()) ? true : false;
}

/*
 * _close_D3D
 *
 * Releases d3drender-side resources.
 * Device shutdown itself is handled by Renderer::Shutdown().
 */
void _close_D3D(void)
{
    ShutDownD3D();
}

/*
 * _renderBegin_D3D
 *
 * Begin a D3D rendering pass.
 * Routes through Renderer so DX9Backend owns BeginScene.
 */
void _renderBegin_D3D(void)
{
    Renderer::BeginFrame();
}

/*
 * _renderEnd_D3D
 *
 * End a D3D rendering pass.
 * Routes through Renderer so DX9Backend owns EndScene.
 */
void _renderEnd_D3D(void)
{
    Renderer::EndFrame();
}

/*
 * TransBoxFill_D3D
 *
 * Kept for link compatibility.
 * Does nothing.
 */
void TransBoxFill_D3D(uint32_t x0, uint32_t y0, uint32_t x1, uint32_t y1)
{
    (void)x0;
    (void)y0;
    (void)x1;
    (void)y1;
}
