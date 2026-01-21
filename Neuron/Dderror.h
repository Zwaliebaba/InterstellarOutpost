#pragma once

#include <d3d9.h>

/* Turn a D3D9 error code into a string */
extern const char* DDErrorToString(HRESULT error);
extern const char* D3D9ErrorToString(HRESULT error);
