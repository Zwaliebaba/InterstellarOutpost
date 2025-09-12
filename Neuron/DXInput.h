#pragma once

#include <dinput.h>

// The direct input object
extern LPDIRECTINPUT8 psDI;

// The direct input mouse object
extern LPDIRECTINPUTDEVICE8 psDIMouse;

// Initialize the Direct X Input system
BOOL DInpInitialize(void);

// Shut down the DX input system
void DInpShutDown(void);

// Aquire or release the mouse
#define DINP_MOUSEACQUIRE       0
#define DINP_MOUSERELEASE       1
extern BOOL DInpMouseAcc(UDWORD aquireType);

// mouse buttons
#define DINP_LMB		0x01
#define DINP_MMB		0x02
#define DINP_RMB		0x04

// Get the current state of the mouse
BOOL DInpGetMouseState(SDWORD* pX, SDWORD* pY, SDWORD* pButtons);

// convert a direct input error to a string
const STRING* DIErrorToString(HRESULT dierror);

