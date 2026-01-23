/*
 * RenderTypes.h
 *
 * Simplified type definitions for the rendering system.
 * Part of the PIE/DX9 simplification effort.
 */
#pragma once

#include <d3d9.h>
#include <cstdint>

/*
 * Blend modes - replaces the complex REND_MODE + TRANSLUCENCY_MODE combinations
 */
enum class BlendMode
{
    Opaque,         // No blending (TRANS_DECAL)
    Alpha,          // Standard alpha blend (TRANS_ALPHA)
    Additive,       // Additive blend for fire, lights (TRANS_ADDITIVE)
    Filter          // Filter/modulate blend (TRANS_FILTER)
};

/*
 * Depth buffer modes - simplified from DEPTH_MODE
 */
enum class DepthMode
{
    TestAndWrite,   // Normal 3D rendering (DEPTH_CMP_LEQ_WRT_ON)
    TestOnly,       // Read-only depth test (DEPTH_CMP_LEQ_WRT_OFF)
    AlwaysWrite,    // Always pass, write depth (DEPTH_CMP_ALWAYS_WRT_ON)
    Disabled        // No depth operations (DEPTH_CMP_ALWAYS_WRT_OFF)
};

/*
 * Screen clear modes
 */
enum class ClearMode
{
    None,           // Don't clear
    Black,          // Clear to black
    Fog             // Clear to fog color
};

/*
 * Transformed & lit vertex for DX9
 * Replaces D3D9TLVERTEX and PIEVERTEX for final rendering
 */
struct RenderVertex
{
    float x, y, z, rhw;     // Transformed position
    D3DCOLOR diffuse;       // Diffuse color (ARGB)
    D3DCOLOR specular;      // Specular color (ARGB)
    float u, v;             // Texture coordinates
};

// Flexible Vertex Format for RenderVertex
#define RENDER_FVF (D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEX1)

/*
 * Color helper union - compatible with existing PIELIGHT
 */
union RenderColor
{
    uint32_t argb;
    struct
    {
        uint8_t b, g, r, a;
    } byte;

    // Factory methods
    static RenderColor FromARGB(uint32_t color)
    {
        RenderColor c;
        c.argb = color;
        return c;
    }

    static RenderColor FromRGBA(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255)
    {
        RenderColor c;
        c.byte.r = r;
        c.byte.g = g;
        c.byte.b = b;
        c.byte.a = a;
        return c;
    }

    static RenderColor White() { return FromRGBA(255, 255, 255, 255); }
    static RenderColor Black() { return FromRGBA(0, 0, 0, 255); }
    static RenderColor Transparent() { return FromARGB(0); }
};

/*
 * Rectangle structure for clipping and drawing
 */
struct RenderRect
{
    int32_t left, top, right, bottom;

    int32_t Width() const { return right - left; }
    int32_t Height() const { return bottom - top; }
    bool Contains(int32_t x, int32_t y) const
    {
        return x >= left && x < right && y >= top && y < bottom;
    }
};

/*
 * Render statistics for debugging
 */
struct RenderStats
{
    uint32_t drawCalls;
    uint32_t triangles;
    uint32_t stateChanges;
    uint32_t textureChanges;

    void Reset()
    {
        drawCalls = triangles = stateChanges = textureChanges = 0;
    }
};

// Forward declarations for existing types (compatibility)
struct iIMDShape;
struct IMAGEFILE;
