/*
 * dderror.h
 *
 * Convert direct draw error codes to an error string.
 *
 */
#ifndef _dderror_h
#define _dderror_h

/* Turn a DD, D3D, or D3DRM error code into a string */
extern STRING* DDErrorToString(HRESULT error);

#endif
