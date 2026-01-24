/*
 * RenderTransforms.h
 *
 * Modern transform stack for the rendering system.
 * Uses DirectXMath for all matrix operations.
 *
 * This layer provides both legacy-compatible and modern interfaces,
 * with the legacy pieMatrix functions still available for gradual migration.
 *
 * Part of the DX12 migration preparation.
 */
#pragma once

#include "GameMath.h"    // For DirectXMath types and Neuron::Math helpers
#include "pieTypes.h"    // For iVector, iPoint (minimal include, no circular deps)
#include <cstdint>
#include <cmath>

// Forward declaration
class IRenderBackend;

/*
 * Transform stack for 3D rendering.
 * Provides both legacy-compatible and modern interfaces.
 */
class RenderTransforms
{
public:
    static RenderTransforms& Get();

    //=========================================================================
    // Initialization
    //=========================================================================

    void Initialize();
    void Reset();

    //=========================================================================
    // Matrix Stack Operations (legacy-compatible)
    //=========================================================================

    /*
     * Push a copy of the current matrix onto the stack.
     * Legacy equivalent: pie_MatBegin()
     */
    void PushMatrix();

    /*
     * Pop the matrix stack.
     * Legacy equivalent: pie_MatEnd()
     */
    void PopMatrix();

    /*
     * Reset matrix stack to identity.
     * Legacy equivalent: pie_MatReset()
     */
    void ResetStack();

    //=========================================================================
    // Transform Operations
    //=========================================================================

    /*
     * Apply translation to current matrix.
     * Legacy equivalent: pie_TRANSLATE(x, y, z)
     *
     * @param x, y, z   Translation in world units
     */
    void Translate(int32_t x, int32_t y, int32_t z);
    void Translate(float x, float y, float z);

    /*
     * Apply rotation around X axis (pitch).
     * Legacy equivalent: pie_MatRotX(angle)
     *
     * @param angle     Angle in legacy format (65536 = 360 degrees)
     */
    void RotateX(int32_t angle);

    /*
     * Apply rotation around Y axis (yaw).
     * Legacy equivalent: pie_MatRotY(angle)
     *
     * @param angle     Angle in legacy format (65536 = 360 degrees)
     */
    void RotateY(int32_t angle);

    /*
     * Apply rotation around Z axis (roll).
     * Legacy equivalent: pie_MatRotZ(angle)
     *
     * @param angle     Angle in legacy format (65536 = 360 degrees)
     */
    void RotateZ(int32_t angle);

    /*
     * Set translation component directly.
     * Legacy equivalent: pie_MATTRANS(x, y, z)
     */
    void SetTranslation(int32_t x, int32_t y, int32_t z);

    //=========================================================================
    // Projection
    //=========================================================================

    /*
     * Project a 3D point to 2D screen coordinates.
     * Legacy equivalent: pie_RotProj()
     *
     * @param v3d       Input 3D point
     * @param v2d       Output 2D point
     * @return          Z depth for sorting
     */
    int32_t RotateProject(const iVector* v3d, iPoint* v2d);

    /*
     * Set geometric offset (screen center).
     * Legacy equivalent: pie_SetGeometricOffset()
     */
    void SetGeometricOffset(int32_t x, int32_t y);

    //=========================================================================
    // Modern API (for new code) - Uses DirectXMath
    //=========================================================================

    /*
     * Get current matrix as XMFLOAT4X4.
     * Converts from legacy fixed-point to floating-point.
     */
    XMFLOAT4X4 GetCurrentMatrix() const;

    /*
     * Get current matrix as XMMATRIX (aligned, SIMD-ready).
     */
    XMMATRIX XM_CALLCONV GetCurrentMatrixAligned() const;

    /*
     * Set current matrix from XMFLOAT4X4.
     * Converts from floating-point to legacy fixed-point.
     */
    void SetCurrentMatrix(const XMFLOAT4X4& matrix);

    /*
     * Set current matrix from XMMATRIX.
     */
    void XM_CALLCONV SetCurrentMatrix(FXMMATRIX matrix);

    /*
     * Apply current transforms to backend.
     * Sets the world matrix on the render backend.
     */
    void ApplyToBackend(IRenderBackend* backend);

    //=========================================================================
    // View/Projection Setup
    //=========================================================================

    /*
     * Set view matrix parameters.
     *
     * @param eyeX, eyeY, eyeZ          Camera position
     * @param targetX, targetY, targetZ Look-at point
     * @param upX, upY, upZ             Up vector
     */
    void SetViewLookAt(float eyeX, float eyeY, float eyeZ,
                       float targetX, float targetY, float targetZ,
                       float upX, float upY, float upZ);

    /*
     * Set perspective projection.
     *
     * @param fovY      Field of view in radians
     * @param aspect    Aspect ratio (width/height)
     * @param nearZ     Near clip plane
     * @param farZ      Far clip plane
     */
    void SetPerspective(float fovY, float aspect, float nearZ, float farZ);

    /*
     * Get view matrix as XMFLOAT4X4.
     */
    const XMFLOAT4X4& GetViewMatrix() const { return m_viewMatrix; }

    /*
     * Get view matrix as XMMATRIX.
     */
    XMMATRIX XM_CALLCONV GetViewMatrixAligned() const { return XMLoadFloat4x4(&m_viewMatrix); }

    /*
     * Get projection matrix as XMFLOAT4X4.
     */
    const XMFLOAT4X4& GetProjectionMatrix() const { return m_projMatrix; }

    /*
     * Get projection matrix as XMMATRIX.
     */
    XMMATRIX XM_CALLCONV GetProjectionMatrixAligned() const { return XMLoadFloat4x4(&m_projMatrix); }

    //=========================================================================
    // Stack State
    //=========================================================================

    int32_t GetStackDepth() const { return m_stackDepth; }
    static constexpr int32_t MaxStackDepth = 8;

private:
    RenderTransforms();

    // Convert legacy angle (0-65536) to radians
    static float LegacyAngleToRadians(int32_t angle);

    // Convert radians to legacy angle
    static int32_t RadiansToLegacyAngle(float radians);

    // Fixed-point conversion constants
    enum { FP12_SHIFT_VAL = 12 };
    enum { FP12_MULT_VAL = (1 << 12) };

    // Stack tracking
    int32_t m_stackDepth;

    // Modern matrices (for new backend) - DirectXMath types
    XMFLOAT4X4 m_viewMatrix;
    XMFLOAT4X4 m_projMatrix;

    // Geometric offset
    int32_t m_offsetX;
    int32_t m_offsetY;
};

//=============================================================================
// Inline Implementation
//=============================================================================

inline RenderTransforms& RenderTransforms::Get()
{
    static RenderTransforms instance;
    return instance;
}

inline RenderTransforms::RenderTransforms()
    : m_stackDepth(0)
    , m_offsetX(0)
    , m_offsetY(0)
{
    XMStoreFloat4x4(&m_viewMatrix, XMMatrixIdentity());
    XMStoreFloat4x4(&m_projMatrix, XMMatrixIdentity());
}

inline void RenderTransforms::Initialize()
{
    Reset();
}

inline float RenderTransforms::LegacyAngleToRadians(int32_t angle)
{
    // Legacy: 65536 = 360 degrees
    // Convert: angle / 65536 * 2 * PI
    constexpr float TWO_PI = 6.28318530718f;
    return (static_cast<float>(angle) / 65536.0f) * TWO_PI;
}

inline int32_t RenderTransforms::RadiansToLegacyAngle(float radians)
{
    constexpr float TWO_PI = 6.28318530718f;
    return static_cast<int32_t>((radians / TWO_PI) * 65536.0f);
}

//=============================================================================
// Legacy Macro Compatibility
// These forward to RenderTransforms for gradual migration.
//=============================================================================

// Uncomment to enable during transition:
// #define RENDER_TRANSFORMS_LEGACY_COMPAT
#ifdef RENDER_TRANSFORMS_LEGACY_COMPAT
    #define pie_MatBegin()      RenderTransforms::Get().PushMatrix()
    #define pie_MatEnd()        RenderTransforms::Get().PopMatrix()
    #define pie_MatRotX(a)      RenderTransforms::Get().RotateX(a)
    #define pie_MatRotY(a)      RenderTransforms::Get().RotateY(a)
    #define pie_MatRotZ(a)      RenderTransforms::Get().RotateZ(a)
#endif
