/*
 * PieMatrix.cpp
 *
 * Matrix functions for the rendering system.
 * Uses DirectXMath for all operations.
 */
#include "pch.h"
#include "pieMatrix.h"
#include "bug.h"
#include "piedef.h"
#include "rendMode.h"

#include <cmath>

#define MATRIX_MAX 8

// Matrix stack
static Matrix aMatrixStack[MATRIX_MAX];
Matrix* psMatrix = &aMatrixStack[0];

static int _MATRIX_INDEX = 0;

//*************************************************************************
// Vector operations
//*************************************************************************


void pie_VectorNormalise(iVector* v)
{
    float fx = static_cast<float>(v->x);
    float fy = static_cast<float>(v->y);
    float fz = static_cast<float>(v->z);
    
    float length = std::sqrt(fx * fx + fy * fy + fz * fz);
    
    if (length > 0.0001f)
    {
        float invLength = 1.0f / length;
        // Output unit vector scaled by 1000 for integer precision
        v->x = static_cast<int32>(fx * invLength * 1000.0f);
        v->y = static_cast<int32>(fy * invLength * 1000.0f);
        v->z = static_cast<int32>(fz * invLength * 1000.0f);
    }
}

void pie_SurfaceNormal(iVector* p1, iVector* p2, iVector* p3, iVector* v)
{
    // Calculate edge vectors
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
    
    // Normalize - output unit vector scaled by 1000 for integer precision
    float length = std::sqrt(nx * nx + ny * ny + nz * nz);
    if (length > 0.0001f)
    {
        float invLength = 1000.0f / length;
        v->x = static_cast<int32>(nx * invLength);
        v->y = static_cast<int32>(ny * invLength);
        v->z = static_cast<int32>(nz * invLength);
    }
    else
    {
        v->x = 0;
        v->y = 1000;  // Default up vector (normalized)
        v->z = 0;
    }
}

//*************************************************************************
// Matrix functions - using floating-point math
//*************************************************************************


void pie_MatReset(void)
{
    psMatrix = &aMatrixStack[0];
    _MATRIX_INDEX = 0;
    
    // Make first matrix identity
    psMatrix->SetIdentity();
}

void pie_MatInit(void)
{
    // Initialize all matrices to identity
    for (int i = 0; i < MATRIX_MAX; i++)
        aMatrixStack[i].SetIdentity();
    
    pie_MatReset();
    
    iV_DEBUG0("pie_MatInit: setup successful (DirectXMath mode)\n");
}

void pie_MatBegin(void)
{
    _MATRIX_INDEX++;
    if (_MATRIX_INDEX > 3)
        ASSERT_TEXT(_MATRIX_INDEX < MATRIX_MAX, "pie_MatBegin past top of the stack");
    psMatrix++;
    aMatrixStack[_MATRIX_INDEX] = aMatrixStack[_MATRIX_INDEX - 1];
}


void pie_MatEnd(void)
{
    _MATRIX_INDEX--;
    ASSERT_TEXT(_MATRIX_INDEX >= 0, "pie_MatEnd of the bottom of the stack");
    psMatrix--;
}

void pie_MatRotY(int y)
{
    if (y == 0) return;
    
    float radians = Neuron::Math::LegacyAngleToRadians(y);
    XMMATRIX current = psMatrix->IsXMMatrix();
    XMMATRIX rotation = XMMatrixRotationY(radians);
    *psMatrix = XMMatrixMultiply(rotation, current);
}

void pie_MatRotZ(int z)
{
    if (z == 0) return;
    
    float radians = Neuron::Math::LegacyAngleToRadians(z);
    XMMATRIX current = psMatrix->IsXMMatrix();
    XMMATRIX rotation = XMMatrixRotationZ(radians);
    *psMatrix = XMMatrixMultiply(rotation, current);
}

void pie_MatRotX(int x)
{
    if (x == 0) return;
    
    float radians = Neuron::Math::LegacyAngleToRadians(x);
    XMMATRIX current = psMatrix->IsXMMatrix();
    XMMATRIX rotation = XMMatrixRotationX(radians);
    *psMatrix = XMMatrixMultiply(rotation, current);
}

int32 pie_RotProj(iVector* v3d, iPoint* v2d)
{
    // Transform point using DirectXMath
    XMVECTOR point = XMVectorSet(
        static_cast<float>(v3d->x), 
        static_cast<float>(v3d->y), 
        static_cast<float>(v3d->z), 
        1.0f
    );
    XMVECTOR transformed = XMVector3Transform(point, psMatrix->IsXMMatrix());
    
    float x = XMVectorGetX(transformed);
    float y = XMVectorGetY(transformed);
    float z = XMVectorGetZ(transformed);
    
    // Depth value for sorting (scaled for bucket system compatibility)
    int32 zz = static_cast<int32>(z / 4.0f);
    
    // Perspective projection
    float perspectiveX = static_cast<float>(1 << rendSurface.xpshift);
    float perspectiveY = static_cast<float>(1 << rendSurface.ypshift);
    
    if (z <= 1.0f)
    {
        // Behind camera or too close
        v2d->x = LONG_WAY;
        v2d->y = LONG_WAY;
    }
    else if (zz < MIN_STRETCHED_Z)
    {
        // Too close to camera
        v2d->x = LONG_WAY;
        v2d->y = LONG_WAY;
    }
    else
    {
        // Perspective projection: screen = center + (coord * perspective / depth)
        v2d->x = rendSurface.xcentre + static_cast<int32>(x * perspectiveX / z);
        v2d->y = rendSurface.ycentre - static_cast<int32>(y * perspectiveY / z);
    }
    
    return zz;
}

void pie_SetGeometricOffset(int x, int y)
{
    rendSurface.xcentre = x;
    rendSurface.ycentre = y;
}


BOOL pie_PieClockwise(PIEVERTEX* s)
{
    return (((s[1].sy - s[0].sy) * (s[2].sx - s[1].sx)) <= ((s[1].sx - s[0].sx) * (s[2].sy - s[1].sy)));
}




