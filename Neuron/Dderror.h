/*
 * dderror.h
 *
 * Convert direct draw error codes to an error string.
 *
 */
#ifndef _dderror_h
#define _dderror_h


#pragma warning (disable : 4201 4214 4115 4514)
#include <windows.h>
#include <ddraw.h>
#include <d3d.h>
#pragma warning (default : 4201 4214 4115)

#include "types.h"

/* Turn a DD, D3D, or D3DRM error code into a string */
extern STRING *DDErrorToString(HRESULT error);

#endif

