#pragma once

#include <d3d9.h>

/* Create a D3D9 texture.
 *
 * Creates a managed texture for use with Direct3D 9.
 */
extern BOOL surfCreate(IDirect3DTexture9** ppTexture,     // The created texture
                       UDWORD width, UDWORD height,       // The size of the texture
                       D3DFORMAT format,                  // The pixel format for the texture
                       BOOL bColourKey);                  // Colour key flag (use alpha channel)

/* Release a texture.
 * This should be used for all textures allocated with surfCreate.
 */
extern void surfRelease(IDirect3DTexture9* pTexture);

/* Copy the data from one texture to another */
extern BOOL surfLoadFromSurface(IDirect3DTexture9* pDest,   // The texture to load to
                                IDirect3DTexture9* pSrc);   // The texture to load from
