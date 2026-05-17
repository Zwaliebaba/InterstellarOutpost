#ifndef _D3DMODE_H_
#define _D3DMODE_H_

/*
 * d3dmode.h
 *
 * Legacy D3D mode functions - implemented in d3dmode.cpp
 * These functions route to DX9Backend via Renderer facade.
 * New code should use Renderer:: namespace instead.
 */

#include "pieTypes.h"

// Legacy function declarations (implemented in d3dmode.cpp)
iBool _mode_D3D(void);
void _close_D3D(void);
void _renderBegin_D3D(void);
void _renderEnd_D3D(void);

// Obsolete stub - does nothing
void TransBoxFill_D3D(uint32_t x0, uint32_t y0, uint32_t x1, uint32_t y1);

#endif	/* _D3DMODE_H_ */
