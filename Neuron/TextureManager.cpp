/*
 * TextureManager.cpp
 *
 * Texture loading and management implementation.
 * This consolidates texture operations from dx6TexMan.cpp and Tex.cpp.
 *
 * Part of the PIE/DX9 simplification effort - Phase 3: Consolidation
 */
#include "pch.h"
#include "TextureManager.h"
#include "dx6TexMan.h"
#include "tex.h"
#include "pieState.h"

namespace TextureManager
{

//-----------------------------------------------------------------------------
// State tracking
//-----------------------------------------------------------------------------

static int32_t s_currentTexture = -1;
static BOOL s_bilinearEnabled = TRUE;

//-----------------------------------------------------------------------------
// Initialization
//-----------------------------------------------------------------------------

BOOL Initialize()
{
    s_currentTexture = -1;
    s_bilinearEnabled = TRUE;
    return dtm_Initialize();
}

void Shutdown()
{
    dtm_ReleaseTextures();
    s_currentTexture = -1;
}

//-----------------------------------------------------------------------------
// Texture Loading
//-----------------------------------------------------------------------------

int LoadTexture(iSprite* sprite, const char* filename, int type,
                BOOL colorKeyed, BOOL fromResource)
{
    return pie_AddBMPtoTexPages(sprite, filename, type, colorKeyed, fromResource);
}

int LoadTextureFromFile(const char* path, const char* filename, int type,
                        BOOL keepPalette, BOOL colorKeyed)
{
    return iV_TexLoadNew(const_cast<char*>(path), const_cast<char*>(filename), 
                         type, keepPalette, colorKeyed);
}

BOOL ReloadTexture(int pageIndex)
{
    return dtm_ReLoadTexture(pageIndex);
}

BOOL ReloadAllTextures()
{
    return dtm_ReloadAllTextures();
}

//-----------------------------------------------------------------------------
// Texture Binding
//-----------------------------------------------------------------------------

void BindTexture(int pageIndex)
{
    if (pageIndex != s_currentTexture)
    {
        s_currentTexture = pageIndex;
        dtm_SetTexturePage(pageIndex);
    }
}

int GetCurrentTexture()
{
    return s_currentTexture;
}

//-----------------------------------------------------------------------------
// Texture Queries
//-----------------------------------------------------------------------------

int FindTexture(const char* filename)
{
    // Search through texture pages for matching filename
    for (int i = 0; i < GetTextureCount(); i++)
    {
        if (_TEX_PAGE[i].name[0] != '\0' && 
            _stricmp(_TEX_PAGE[i].name, filename) == 0)
        {
            return i;
        }
    }
    return -1;
}

int GetTextureCount()
{
    return _TEX_INDEX;
}

int GetMaxTextures()
{
    return iV_TEX_MAX;
}

//-----------------------------------------------------------------------------
// Special Textures
//-----------------------------------------------------------------------------

BOOL LoadRadarTexture(const uint8_t* radarBuffer)
{
    return dtm_LoadRadarSurface(radarBuffer);
}

int GetRadarTextureSize()
{
    return dtm_GetRadarTexImageSize();
}

//-----------------------------------------------------------------------------
// Texture Memory Management
//-----------------------------------------------------------------------------

BOOL ReleaseTextures()
{
    s_currentTexture = -1;
    return dtm_ReleaseTextures();
}

BOOL RestoreTextures()
{
    return dtm_RestoreTextures();
}

//-----------------------------------------------------------------------------
// Filtering
//-----------------------------------------------------------------------------

void SetBilinearFilter(BOOL bilinear)
{
    if (s_bilinearEnabled != bilinear)
    {
        s_bilinearEnabled = bilinear;
        dx6_SetBilinear(bilinear);
    }
}

BOOL GetBilinearFilter()
{
    return s_bilinearEnabled;
}

} // namespace TextureManager
