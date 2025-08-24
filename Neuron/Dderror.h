#pragma once

#include <d3d.h>
#pragma warning (default : 4201 4214 4115)

/* Turn a DD, D3D, or D3DRM error code into a string */
extern const STRING* DDErrorToString(HRESULT error);
