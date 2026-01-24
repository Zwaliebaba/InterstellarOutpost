/*
 * RenderTypes.h
 *
 * Simplified type definitions for the rendering system.
 * API-agnostic - no D3D types in public interface.
 *
 * Part of the DX12 migration preparation.
 */
#pragma once

#include <cstdint>

// Include opaque handles and descriptors
#include "RenderHandles.h"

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
 * API-agnostic color type (ARGB format, 32-bit).
 * Use instead of D3DCOLOR.
 */
using ColorValue = uint32_t;

// Color construction macros (ARGB format)
#define MAKE_COLOR_ARGB(a, r, g, b) \
    ((ColorValue)(((a) << 24) | ((r) << 16) | ((g) << 8) | (b)))
#define MAKE_COLOR_RGB(r, g, b) MAKE_COLOR_ARGB(255, r, g, b)
#define COLOR_GET_A(c) (((c) >> 24) & 0xFF)
#define COLOR_GET_R(c) (((c) >> 16) & 0xFF)
#define COLOR_GET_G(c) (((c) >> 8) & 0xFF)
#define COLOR_GET_B(c) ((c) & 0xFF)

/*
 * Transformed & lit vertex for 2D/UI rendering.
 * API-agnostic version of D3D9TLVERTEX/PIEVERTEX.
 */
struct RenderVertex
{
    float x, y, z, rhw;     // Transformed position (rhw = 1/w)
    ColorValue diffuse;     // Diffuse color (ARGB)
    ColorValue specular;    // Specular color (ARGB)
    float u, v;             // Texture coordinates
};

// Note: FVF definition moved to DX9Backend (D3D9-specific)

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
