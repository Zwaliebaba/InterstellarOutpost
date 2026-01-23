/*
 * TextureManager.h
 *
 * Texture loading and management interface.
 * This consolidates texture operations from dx6TexMan.cpp and Tex.cpp.
 *
 * Part of the PIE/DX9 simplification effort - Phase 1: Facade Layer
 *
 * In Phase 2+, this will absorb the implementations from:
 *   - dx6TexMan.cpp (DX texture surface management)
 *   - Tex.cpp (texture page loading and lookup)
 */
#pragma once

#include <d3d9.h>
#include "pieTypes.h"

namespace TextureManager
{
    //-------------------------------------------------------------------------
    // Initialization
    //-------------------------------------------------------------------------

    /*
     * Initialize the texture management system.
     *
     * @return  TRUE on success
     */
    BOOL Initialize();

    /*
     * Shutdown the texture management system and release all textures.
     */
    void Shutdown();

    //-------------------------------------------------------------------------
    // Texture Loading
    //-------------------------------------------------------------------------

    /*
     * Load a texture from a bitmap sprite into a texture page slot.
     *
     * @param sprite        Source sprite data
     * @param filename      Texture filename (for lookup/caching)
     * @param type          Texture type (0 = PCX)
     * @param colorKeyed    TRUE if texture uses color keying (transparency)
     * @param fromResource  TRUE if loaded from resource system
     * @return              Texture page index, or -1 on failure
     */
    int LoadTexture(iSprite* sprite, const char* filename, int type, 
                    BOOL colorKeyed, BOOL fromResource);

    /*
     * Load a texture from file.
     *
     * @param path          Directory path
     * @param filename      Texture filename
     * @param type          Texture type
     * @param keepPalette   TRUE to preserve palette data
     * @param colorKeyed    TRUE if texture uses color keying
     * @return              Texture page index, or -1 on failure
     */
    int LoadTextureFromFile(const char* path, const char* filename, int type,
                            BOOL keepPalette, BOOL colorKeyed);

    /*
     * Reload a specific texture page (e.g., after device reset).
     *
     * @param pageIndex     Texture page to reload
     * @return              TRUE on success
     */
    BOOL ReloadTexture(int pageIndex);

    /*
     * Reload all textures (e.g., after device reset).
     *
     * @return              TRUE on success
     */
    BOOL ReloadAllTextures();

    //-------------------------------------------------------------------------
    // Texture Binding
    //-------------------------------------------------------------------------

    /*
     * Bind a texture page for rendering.
     *
     * @param pageIndex     Texture page index, or -1 to unbind
     */
    void BindTexture(int pageIndex);

    /*
     * Get the current bound texture page.
     *
     * @return              Current texture page index, or -1 if none
     */
    int GetCurrentTexture();

    //-------------------------------------------------------------------------
    // Texture Queries
    //-------------------------------------------------------------------------

    /*
     * Find a texture page by filename.
     *
     * @param filename      Texture filename to search for
     * @return              Texture page index, or -1 if not found
     */
    int FindTexture(const char* filename);

    /*
     * Get the total number of loaded texture pages.
     *
     * @return              Number of texture pages
     */
    int GetTextureCount();

    /*
     * Get the maximum number of texture pages supported.
     *
     * @return              Maximum texture page count
     */
    int GetMaxTextures();

    //-------------------------------------------------------------------------
    // Special Textures
    //-------------------------------------------------------------------------

    /*
     * Load radar data into the radar texture.
     *
     * @param radarBuffer   Radar image data
     * @return              TRUE on success
     */
    BOOL LoadRadarTexture(const uint8_t* radarBuffer);

    /*
     * Get the radar texture image size.
     *
     * @return              Radar texture size (width = height)
     */
    int GetRadarTextureSize();

    //-------------------------------------------------------------------------
    // Texture Memory Management
    //-------------------------------------------------------------------------

    /*
     * Release all GPU texture resources.
     * Call before device reset.
     *
     * @return              TRUE on success
     */
    BOOL ReleaseTextures();

    /*
     * Restore all GPU texture resources.
     * Call after device reset.
     *
     * @return              TRUE on success
     */
    BOOL RestoreTextures();

    //-------------------------------------------------------------------------
    // Filtering
    //-------------------------------------------------------------------------

    /*
     * Set the global texture filtering mode.
     *
     * @param bilinear      TRUE for bilinear filtering, FALSE for point
     */
    void SetBilinearFilter(BOOL bilinear);

    /*
     * Get the current texture filtering mode.
     *
     * @return              TRUE if bilinear filtering is enabled
     */
    BOOL GetBilinearFilter();

} // namespace TextureManager
