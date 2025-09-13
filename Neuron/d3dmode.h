#ifndef _D3DMODE_H_
#define _D3DMODE_H_

iBool _mode_D3D_RGB(void);
iBool _mode_D3D_HAL(void);
iBool _mode_D3D_REF(void);
void _close_D3D(void);
void _renderBegin_D3D(void);
void _renderEnd_D3D(void);

void TransBoxFill_D3D(UDWORD x0, UDWORD y0, UDWORD x1, UDWORD y1);

/**********************************************************************/

#endif	/* _IVID3D_H_ */
