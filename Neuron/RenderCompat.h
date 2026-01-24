/*
 * RenderCompat.h
 *
 * Compatibility layer for migrating from PIE to Renderer API.
 * Include this instead of individual PIE headers to get both APIs.
 *
 * Usage:
 *   // Old code:
 *   #include "pieState.h"
 *   #include "pieBlitFunc.h"
 *   pie_BoxFill(x0, y0, x1, y1, color);
 *
 *   // New code:
 *   #include "RenderCompat.h"
 *   Renderer::DrawFilledBox(x0, y0, x1, y1, color);
 *
 * During transition, both APIs are available. After migration,
 * switch to including just "Renderer.h".
 */
#pragma once

// New unified API
#include "Renderer.h"
#include "RenderStateCache.h"
#include "RenderTransforms.h"

// Legacy PIE headers (for compatibility during transition)
#include "piedef.h"
#include "pieTypes.h"
#include "pieState.h"
#include "pieBlitFunc.h"
#include "pieMatrix.h"
#include "pieclip.h"

//=============================================================================
// Migration Macros
// Enable these to automatically redirect PIE calls to Renderer API.
// Uncomment sections as migration progresses.
//=============================================================================

// Uncomment to redirect 2D drawing:
/*
#define pie_Line(x0, y0, x1, y1, c)          Renderer::DrawLine(x0, y0, x1, y1, c)
#define pie_Box(x0, y0, x1, y1, c)           Renderer::DrawBox(x0, y0, x1, y1, c)
#define pie_BoxFill(x0, y0, x1, y1, c)       Renderer::DrawFilledBox(x0, y0, x1, y1, c)
#define pie_BoxFillIndex(x0, y0, x1, y1, c)  Renderer::DrawFilledBoxIndex(x0, y0, x1, y1, c)
#define pie_TransBoxFill(x0, y0, x1, y1)     Renderer::DrawTransBox(x0, y0, x1, y1)
*/

// Uncomment to redirect state management:
/*
#define pie_SetFogStatus(e)          Renderer::SetFogEnabled(e)
#define pie_SetFogColour(c)          Renderer::SetFogColor(c)
#define pie_GetFogColour()           Renderer::GetFogColor()
#define pie_GetFogStatus()           Renderer::IsFogEnabled()
#define pie_SetBilinear(e)           Renderer::SetBilinearFilter(e)
#define pie_GetBilinear()            Renderer::GetBilinearFilter()
*/

// Uncomment to redirect frame management:
/*
#define pie_GlobalRenderBegin()      Renderer::BeginFrame()
#define pie_GlobalRenderEnd()        Renderer::EndFrame()
*/

// Uncomment to redirect matrix operations:
/*
#define pie_MatBegin()               RenderTransforms::Get().PushMatrix()
#define pie_MatEnd()                 RenderTransforms::Get().PopMatrix()
#define pie_MatRotX(a)               RenderTransforms::Get().RotateX(a)
#define pie_MatRotY(a)               RenderTransforms::Get().RotateY(a)
#define pie_MatRotZ(a)               RenderTransforms::Get().RotateZ(a)
*/

//=============================================================================
// Helper Functions for Common Migration Patterns
//=============================================================================

namespace RenderCompat
{
    // Convert legacy depth mode to new enum
    inline DepthMode ConvertDepthMode(DEPTH_MODE legacy)
    {
        switch (legacy)
        {
        case DEPTH_CMP_LEQ_WRT_ON:     return DepthMode::TestAndWrite;
        case DEPTH_CMP_LEQ_WRT_OFF:    return DepthMode::TestOnly;
        case DEPTH_CMP_ALWAYS_WRT_ON:  return DepthMode::AlwaysWrite;
        case DEPTH_CMP_ALWAYS_WRT_OFF: return DepthMode::Disabled;
        default:                       return DepthMode::TestAndWrite;
        }
    }

    // Convert legacy rend mode to new blend mode
    inline BlendMode ConvertBlendMode(REND_MODE legacy)
    {
        switch (legacy)
        {
        case REND_GOURAUD_TEX:
        case REND_TEXT:
        case REND_FLAT:
            return BlendMode::Opaque;

        case REND_ALPHA_TEX:
        case REND_ALPHA_TEXT:
        case REND_ALPHA_FLAT:
        case REND_ALPHA_ITERATED:
            return BlendMode::Alpha;

        case REND_ADDITIVE_TEX:
            return BlendMode::Additive;

        case REND_FILTER_FLAT:
        case REND_FILTER_ITERATED:
            return BlendMode::Filter;

        default:
            return BlendMode::Opaque;
        }
    }

    // Set depth mode using new API but accepting legacy enum
    inline void SetDepthMode(DEPTH_MODE legacy)
    {
        Renderer::SetDepthMode(ConvertDepthMode(legacy));
    }

    // Set blend mode using new API but accepting legacy enum
    inline void SetBlendMode(REND_MODE legacy)
    {
        Renderer::SetBlendMode(ConvertBlendMode(legacy));
    }

    //=========================================================================
    // DirectXMath Conversion Helpers for Legacy Code
    //=========================================================================

    // Convert legacy SDMATRIX to DirectXMath XMFLOAT4X4
    inline XMFLOAT4X4 SDMatrixToXMFloat4x4(const SDMATRIX* pMatrix)
    {
        XMFLOAT4X4 result;
        if (pMatrix)
        {
            const float scale = 1.0f / static_cast<float>(FP12_MULTIPLIER);
            result._11 = pMatrix->a * scale; result._12 = pMatrix->b * scale; result._13 = pMatrix->c * scale; result._14 = 0.0f;
            result._21 = pMatrix->d * scale; result._22 = pMatrix->e * scale; result._23 = pMatrix->f * scale; result._24 = 0.0f;
            result._31 = pMatrix->g * scale; result._32 = pMatrix->h * scale; result._33 = pMatrix->i * scale; result._34 = 0.0f;
            result._41 = pMatrix->j * scale; result._42 = pMatrix->k * scale; result._43 = pMatrix->l * scale; result._44 = 1.0f;
        }
        else
        {
            XMStoreFloat4x4(&result, XMMatrixIdentity());
        }
        return result;
    }

    // Convert DirectXMath XMFLOAT4X4 to legacy SDMATRIX
    inline void XMFloat4x4ToSDMatrix(const XMFLOAT4X4& matrix, SDMATRIX* pMatrix)
    {
        if (pMatrix)
        {
            const float scale = static_cast<float>(FP12_MULTIPLIER);
            pMatrix->a = static_cast<SDWORD>(matrix._11 * scale);
            pMatrix->b = static_cast<SDWORD>(matrix._12 * scale);
            pMatrix->c = static_cast<SDWORD>(matrix._13 * scale);
            pMatrix->d = static_cast<SDWORD>(matrix._21 * scale);
            pMatrix->e = static_cast<SDWORD>(matrix._22 * scale);
            pMatrix->f = static_cast<SDWORD>(matrix._23 * scale);
            pMatrix->g = static_cast<SDWORD>(matrix._31 * scale);
            pMatrix->h = static_cast<SDWORD>(matrix._32 * scale);
            pMatrix->i = static_cast<SDWORD>(matrix._33 * scale);
            pMatrix->j = static_cast<SDWORD>(matrix._41 * scale);
            pMatrix->k = static_cast<SDWORD>(matrix._42 * scale);
            pMatrix->l = static_cast<SDWORD>(matrix._43 * scale);
        }
    }

    // Convert legacy iVector to DirectXMath XMVECTOR
    inline XMVECTOR iVectorToXMVector(const iVector& v)
    {
        return XMVectorSet(static_cast<float>(v.x), static_cast<float>(v.y), static_cast<float>(v.z), 0.0f);
    }

    // Convert DirectXMath XMVECTOR to legacy iVector
    inline iVector XMVectorToiVector(FXMVECTOR v)
    {
        iVector result;
        result.x = static_cast<int32>(XMVectorGetX(v));
        result.y = static_cast<int32>(XMVectorGetY(v));
        result.z = static_cast<int32>(XMVectorGetZ(v));
        return result;
    }

    // Convert legacy angle (0-65536 = 0-360 degrees) to radians
    inline float LegacyAngleToRadians(int32_t angle)
    {
        return (static_cast<float>(angle) / 65536.0f) * XM_2PI;
    }

    // Convert radians to legacy angle (0-65536 = 0-360 degrees)
    inline int32_t RadiansToLegacyAngle(float radians)
    {
        return static_cast<int32_t>((radians / XM_2PI) * 65536.0f);
    }
}
