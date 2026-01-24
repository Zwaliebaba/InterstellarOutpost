/*
 * PieMatrix.cpp
 *
 * Matrix functions for the rendering system.
 * Uses floating-point math with std::sin/std::cos.
 */
#include "pch.h"
#include "pieMatrix.h"
#include "bug.h"
#include "piedef.h"
#include "rendMode.h"

#include <cmath>

/*
 * Local Definitions
 */

#define MATRIX_MAX 8

// Floating-point matrix stack
static FMATRIX aMatrixStack[MATRIX_MAX];
FMATRIX* psMatrix = &aMatrixStack[0];

// Identity matrix
static const FMATRIX _MATRIX_ID = {
    1.0f, 0.0f, 0.0f,   // Row 0 (X axis)
    0.0f, 1.0f, 0.0f,   // Row 1 (Y axis)
    0.0f, 0.0f, 1.0f,   // Row 2 (Z axis)
    0.0f, 0.0f, 0.0f    // Row 3 (Translation)
};

static int _MATRIX_INDEX = 0;

//*************************************************************************
// Vector operations - using floating-point, outputs true unit vectors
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
        // Output unit vector scaled by 1000 for integer precision (not FP12)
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
        v->y = 4096;  // Default up vector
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
    *psMatrix = _MATRIX_ID;
}

void pie_MatInit(void)
{
    // Initialize all matrices to identity
    for (int i = 0; i < MATRIX_MAX; i++)
        aMatrixStack[i] = _MATRIX_ID;
    
    pie_MatReset();
    
    iV_DEBUG0("pie_MatInit: setup successful (floating-point mode)\n");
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
    
    float c = COS(y);
    float s = SIN(y);
    
    // Rotate around Y axis
    float t;
    
    t = c * psMatrix->a - s * psMatrix->g;
    psMatrix->g = s * psMatrix->a + c * psMatrix->g;
    psMatrix->a = t;
    
    t = c * psMatrix->b - s * psMatrix->h;
    psMatrix->h = s * psMatrix->b + c * psMatrix->h;
    psMatrix->b = t;
    
    t = c * psMatrix->c - s * psMatrix->i;
    psMatrix->i = s * psMatrix->c + c * psMatrix->i;
    psMatrix->c = t;
}

void pie_MatRotZ(int z)
{
    if (z == 0) return;
    
    float c = COS(z);
    float s = SIN(z);
    
    // Rotate around Z axis
    float t;
    
    t = c * psMatrix->a + s * psMatrix->d;
    psMatrix->d = c * psMatrix->d - s * psMatrix->a;
    psMatrix->a = t;
    
    t = c * psMatrix->b + s * psMatrix->e;
    psMatrix->e = c * psMatrix->e - s * psMatrix->b;
    psMatrix->b = t;
    
    t = c * psMatrix->c + s * psMatrix->f;
    psMatrix->f = c * psMatrix->f - s * psMatrix->c;
    psMatrix->c = t;
}

void pie_MatRotX(int x)
{
    if (x == 0) return;
    
    float c = COS(x);
    float s = SIN(x);
    
    // Rotate around X axis
    float t;
    
    t = c * psMatrix->d + s * psMatrix->g;
    psMatrix->g = c * psMatrix->g - s * psMatrix->d;
    psMatrix->d = t;
    
    t = c * psMatrix->e + s * psMatrix->h;
    psMatrix->h = c * psMatrix->h - s * psMatrix->e;
    psMatrix->e = t;
    
    t = c * psMatrix->f + s * psMatrix->i;
    psMatrix->i = c * psMatrix->i - s * psMatrix->f;
    psMatrix->f = t;
}

int32 pie_RotProj(iVector* v3d, iPoint* v2d)
{
    // Transform point by matrix
    float x = v3d->x * psMatrix->a + v3d->y * psMatrix->d + v3d->z * psMatrix->g + psMatrix->j;
    float y = v3d->x * psMatrix->b + v3d->y * psMatrix->e + v3d->z * psMatrix->h + psMatrix->k;
    float z = v3d->x * psMatrix->c + v3d->y * psMatrix->f + v3d->z * psMatrix->i + psMatrix->l;
    
    // Depth value for sorting (scale to match old FP12 range expectations)
    // Old system: z was in FP12 scale (world * 4096), then >> STRETCHED_Z_SHIFT
    // New system: z is in world units, so we just divide by a smaller amount
    // STRETCHED_Z_SHIFT was 10, FP12_SHIFT was 12, difference is 2, so divide by 4
    int32 zz = static_cast<int32>(z / 4.0f);
    
    // Perspective projection
    // The shift values encode the field of view / perspective factor
    // screen_x = center + x * perspective_scale / z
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




