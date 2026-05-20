/*
 * Transform.cpp - 3D Transform System Implementation
 *
 * Pure DirectXMath-based transform stack.
 */
#include "pch.h"
#include "Transform.h"
#include "pieTypes.h"
#include "rendMode.h"
#include "piedef.h"
#include <cmath>

using namespace DirectX;

namespace
{
    // Matrix stack
    XMFLOAT4X4 g_matrixStack[Transform::MaxStackDepth];
    int32_t g_stackIndex = 0;
    
    // Screen center for projection
    int32_t g_screenCenterX = 0;
    int32_t g_screenCenterY = 0;
}

// Global pointer to current matrix (for legacy code)
XMFLOAT4X4* g_pCurrentMatrix = &g_matrixStack[0];

namespace Transform
{
    void Initialize()
    {
        // Initialize all matrices to identity
        for (int i = 0; i < MaxStackDepth; i++)
        {
            XMStoreFloat4x4(&g_matrixStack[i], XMMatrixIdentity());
        }
        g_stackIndex = 0;
        g_pCurrentMatrix = &g_matrixStack[0];
    }
    
    void Shutdown()
    {
        // Nothing to clean up
    }
    
    void Push()
    {
        if (g_stackIndex < MaxStackDepth - 1)
        {
            g_matrixStack[g_stackIndex + 1] = g_matrixStack[g_stackIndex];
            g_stackIndex++;
            g_pCurrentMatrix = &g_matrixStack[g_stackIndex];
        }
    }
    
    void Pop()
    {
        if (g_stackIndex > 0)
        {
            g_stackIndex--;
            g_pCurrentMatrix = &g_matrixStack[g_stackIndex];
        }
    }
    
    void Reset()
    {
        g_stackIndex = 0;
        g_pCurrentMatrix = &g_matrixStack[0];
        XMStoreFloat4x4(g_pCurrentMatrix, XMMatrixIdentity());
    }
    
    void RotateX(int32_t angle)
    {
        if (angle == 0) return;
        RotateXRadians(AngleToRadians(angle));
    }
    
    void RotateY(int32_t angle)
    {
        if (angle == 0) return;
        RotateYRadians(AngleToRadians(angle));
    }
    
    void RotateZ(int32_t angle)
    {
        if (angle == 0) return;
        RotateZRadians(AngleToRadians(angle));
    }
    
    void RotateXRadians(float radians)
    {
        if (radians == 0.0f) return;
        
        XMMATRIX current = XMLoadFloat4x4(g_pCurrentMatrix);
        XMMATRIX rotation = XMMatrixRotationX(radians);
        XMStoreFloat4x4(g_pCurrentMatrix, XMMatrixMultiply(rotation, current));
    }
    
    void RotateYRadians(float radians)
    {
        if (radians == 0.0f) return;
        
        XMMATRIX current = XMLoadFloat4x4(g_pCurrentMatrix);
        XMMATRIX rotation = XMMatrixRotationY(radians);
        XMStoreFloat4x4(g_pCurrentMatrix, XMMatrixMultiply(rotation, current));
    }
    
    void RotateZRadians(float radians)
    {
        if (radians == 0.0f) return;
        
        XMMATRIX current = XMLoadFloat4x4(g_pCurrentMatrix);
        XMMATRIX rotation = XMMatrixRotationZ(radians);
        XMStoreFloat4x4(g_pCurrentMatrix, XMMatrixMultiply(rotation, current));
    }
    
    
    void Translate(int32_t x, int32_t y, int32_t z)
    {
        // Object-space translation (multiply by rotation part)
        g_pCurrentMatrix->_41 += x * g_pCurrentMatrix->_11 + y * g_pCurrentMatrix->_21 + z * g_pCurrentMatrix->_31;
        g_pCurrentMatrix->_42 += x * g_pCurrentMatrix->_12 + y * g_pCurrentMatrix->_22 + z * g_pCurrentMatrix->_32;
        g_pCurrentMatrix->_43 += x * g_pCurrentMatrix->_13 + y * g_pCurrentMatrix->_23 + z * g_pCurrentMatrix->_33;
    }
    
    void Translate(float x, float y, float z)
    {
        g_pCurrentMatrix->_41 += x * g_pCurrentMatrix->_11 + y * g_pCurrentMatrix->_21 + z * g_pCurrentMatrix->_31;
        g_pCurrentMatrix->_42 += x * g_pCurrentMatrix->_12 + y * g_pCurrentMatrix->_22 + z * g_pCurrentMatrix->_32;
        g_pCurrentMatrix->_43 += x * g_pCurrentMatrix->_13 + y * g_pCurrentMatrix->_23 + z * g_pCurrentMatrix->_33;
    }
    
    void SetTranslation(int32_t x, int32_t y, int32_t z)
    {
        g_pCurrentMatrix->_41 = static_cast<float>(x);
        g_pCurrentMatrix->_42 = static_cast<float>(y);
        g_pCurrentMatrix->_43 = static_cast<float>(z);
    }
    
    void SetTranslation(float x, float y, float z)
    {
        g_pCurrentMatrix->_41 = x;
        g_pCurrentMatrix->_42 = y;
        g_pCurrentMatrix->_43 = z;
    }
    
    void Scale(float factor)
    {
        g_pCurrentMatrix->_11 *= factor;
        g_pCurrentMatrix->_12 *= factor;
        g_pCurrentMatrix->_13 *= factor;
        g_pCurrentMatrix->_21 *= factor;
        g_pCurrentMatrix->_22 *= factor;
        g_pCurrentMatrix->_23 *= factor;
        g_pCurrentMatrix->_31 *= factor;
        g_pCurrentMatrix->_32 *= factor;
        g_pCurrentMatrix->_33 *= factor;
    }
    
    void SetScreenCenter(int32_t x, int32_t y)
    {
        g_screenCenterX = x;
        g_screenCenterY = y;
        rendSurface.xcentre = x;
        rendSurface.ycentre = y;
    }
    
    int32_t Project(const iVector* v3d, iPoint* v2d)
    {
        // Transform point
        XMVECTOR point = XMVectorSet(
            static_cast<float>(v3d->x),
            static_cast<float>(v3d->y),
            static_cast<float>(v3d->z),
            1.0f
        );
        XMMATRIX mat = XMLoadFloat4x4(g_pCurrentMatrix);
        XMVECTOR transformed = XMVector3Transform(point, mat);
        
        float x = XMVectorGetX(transformed);
        float y = XMVectorGetY(transformed);
        float z = XMVectorGetZ(transformed);
        
        // Depth for sorting
        int32_t zz = static_cast<int32_t>(z / 4.0f);
        
        // Perspective projection
        float perspX = static_cast<float>(1 << rendSurface.xpshift);
        float perspY = static_cast<float>(1 << rendSurface.ypshift);
        
        if (z <= 1.0f || zz < MIN_STRETCHED_Z)
        {
            v2d->x = LONG_WAY;
            v2d->y = LONG_WAY;
        }
        else
        {
            v2d->x = rendSurface.xcentre + static_cast<int32_t>(x * perspX / z);
            v2d->y = rendSurface.ycentre - static_cast<int32_t>(y * perspY / z);
        }
        
        return zz;
    }
    
    void TransformPoint(float x, float y, float z, float& outX, float& outY, float& outZ)
    {
        XMVECTOR point = XMVectorSet(x, y, z, 1.0f);
        XMMATRIX mat = XMLoadFloat4x4(g_pCurrentMatrix);
        XMVECTOR transformed = XMVector3Transform(point, mat);

        outX = XMVectorGetX(transformed);
        outY = XMVectorGetY(transformed);
        outZ = XMVectorGetZ(transformed);
    }

    void RotateProject(int32_t x, int32_t y, int32_t z, int32_t& outX, int32_t& outY)
    {
        float rx, ry, rz;
        TransformPoint(static_cast<float>(x), static_cast<float>(y), static_cast<float>(z), rx, ry, rz);
        if (rz > 1.0f)
        {
            float perspX = static_cast<float>(1 << rendSurface.xpshift);
            float perspY = static_cast<float>(1 << rendSurface.ypshift);
            outX = rendSurface.xcentre + static_cast<int32_t>(rx * perspX / rz);
            outY = rendSurface.ycentre - static_cast<int32_t>(ry * perspY / rz);
        }
        else
        {
            outX = LONG_WAY;
            outY = LONG_WAY;
        }
    }

    void RotateTranslate(int32_t x, int32_t y, int32_t z, int32_t& outX, int32_t& outY, int32_t& outZ)
    {
        float ox, oy, oz;
        TransformPoint(static_cast<float>(x), static_cast<float>(y), static_cast<float>(z), ox, oy, oz);
        outX = static_cast<int32_t>(ox);
        outY = static_cast<int32_t>(oy);
        outZ = static_cast<int32_t>(oz);
    }
    
    XMMATRIX GetMatrix()
    {
        return XMLoadFloat4x4(g_pCurrentMatrix);
    }
    
    const XMFLOAT4X4& GetMatrixF()
    {
        return *g_pCurrentMatrix;
    }
    
    XMFLOAT4X4* GetMatrixPtr()
    {
        return g_pCurrentMatrix;
    }
    
    void SetMatrix(FXMMATRIX matrix)
    {
        XMStoreFloat4x4(g_pCurrentMatrix, matrix);
    }
    
    void SetMatrix(const XMFLOAT4X4& matrix)
    {
        *g_pCurrentMatrix = matrix;
    }
    
    void NormalizeVector(iVector* v)
    {
        float fx = static_cast<float>(v->x);
        float fy = static_cast<float>(v->y);
        float fz = static_cast<float>(v->z);
        
        float length = std::sqrt(fx * fx + fy * fy + fz * fz);
        
        if (length > 0.0001f)
        {
            float invLength = 1000.0f / length;  // Scale by 1000 for integer precision
            v->x = static_cast<int32_t>(fx * invLength);
            v->y = static_cast<int32_t>(fy * invLength);
            v->z = static_cast<int32_t>(fz * invLength);
        }
    }
    
    void SurfaceNormal(const iVector* p1, const iVector* p2, const iVector* p3, iVector* normal)
    {
        // Edge vectors
        float ax = static_cast<float>(p3->x - p1->x);
        float ay = static_cast<float>(p3->y - p1->y);
        float az = static_cast<float>(p3->z - p1->z);
        
        float bx = static_cast<float>(p2->x - p1->x);
        float by = static_cast<float>(p2->y - p1->y);
        float bz = static_cast<float>(p2->z - p1->z);
        
        // Cross product
        float nx = ay * bz - az * by;
        float ny = az * bx - ax * bz;
        float nz = ax * by - ay * bx;
        
        // Normalize
        float length = std::sqrt(nx * nx + ny * ny + nz * nz);
        if (length > 0.0001f)
        {
            float invLength = 1000.0f / length;
            normal->x = static_cast<int32_t>(nx * invLength);
            normal->y = static_cast<int32_t>(ny * invLength);
            normal->z = static_cast<int32_t>(nz * invLength);
        }
        else
        {
            normal->x = 0;
            normal->y = 1000;  // Default up
            normal->z = 0;
        }
    }
}
