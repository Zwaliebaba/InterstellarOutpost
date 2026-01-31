/*
 * d3dmode.cpp
 *
 * Legacy D3D mode function implementations.
 * These functions route to DX9Backend via Renderer facade.
 *
 * Part of DX9Backend activation - connects legacy PIE system to modern backend.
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
 * Legacy code calls this to check if D3D is available.
 */
iBool _mode_D3D(void)
{
    DX9Backend* backend = Renderer::GetDX9Backend();
    return (backend && backend->GetDevice()) ? TRUE : FALSE;
}

/*
 * _close_D3D
 *
 * Legacy shutdown function.
 * Cleans up d3drender state. Device shutdown is handled by Renderer::Shutdown().
 */
void _close_D3D(void)
{
    ShutDownD3D();
}

/*
 * _renderBegin_D3D
 *
 * Begin a D3D rendering pass.
 * Routes to legacy BeginSceneD3D which uses device from DX9Backend.
 */
void _renderBegin_D3D(void)
{
    BeginSceneD3D();
}

/*
 * _renderEnd_D3D
 *
 * End a D3D rendering pass.
 * Routes to legacy EndSceneD3D which uses device from DX9Backend.
 */
void _renderEnd_D3D(void)
{
    EndSceneD3D();
}

/*
 * TransBoxFill_D3D
 *
 * Obsolete function - kept for link compatibility.
 * Does nothing.
 */
void TransBoxFill_D3D(UDWORD x0, UDWORD y0, UDWORD x1, UDWORD y1)
{
    // Obsolete stub - does nothing
    (void)x0;
    (void)y0;
    (void)x1;
    (void)y1;
}
