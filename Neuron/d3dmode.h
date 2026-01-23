#ifndef _D3DMODE_H_
#define _D3DMODE_H_

/*
 * d3dmode.h
 *
 * Legacy D3D mode functions - now implemented in DX9Context.cpp
 * These declarations kept for backward compatibility.
 * New code should use DX9Context:: namespace instead.
 */

// Legacy function declarations (implemented in DX9Context.cpp)
iBool _mode_D3D(void);
void _close_D3D(void);
void _renderBegin_D3D(void);
void _renderEnd_D3D(void);

// Obsolete stub - does nothing
void TransBoxFill_D3D(UDWORD x0, UDWORD y0, UDWORD x1, UDWORD y1);

#endif	/* _D3DMODE_H_ */
