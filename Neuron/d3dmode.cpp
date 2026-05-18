/*
 * d3dmode.cpp
 *
 * Legacy DX9 PIE-mode bridge. The renderer is now permanently DX12 and the
 * DX12 frame is driven by Screen.cpp, so these functions are no longer
 * referenced. They are reduced to inert no-ops here and the whole file is
 * scheduled for removal.
 */
#include "pch.h"
#include "d3dmode.h"

/*
 * _mode_D3D
 *
 * No-op. The renderer is always available under DX12.
 */
iBool _mode_D3D(void)
{
    return true;
}

/*
 * _close_D3D
 *
 * No-op. Device shutdown is handled by Renderer::Shutdown().
 */
void _close_D3D(void)
{
}

/*
 * _renderBegin_D3D
 *
 * No-op. The DX12 frame is driven by Screen.cpp.
 */
void _renderBegin_D3D(void)
{
}

/*
 * _renderEnd_D3D
 *
 * No-op. The DX12 frame is driven by Screen.cpp.
 */
void _renderEnd_D3D(void)
{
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
