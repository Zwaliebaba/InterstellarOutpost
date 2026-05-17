#pragma once

#include <d3d9.h>

/* Turn a D3D9 error code into a string */
const char* DDErrorToString(HRESULT error);
const char* D3D9ErrorToString(HRESULT error);
