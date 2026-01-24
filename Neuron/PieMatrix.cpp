/*
 * PieMatrix.cpp
 *
 * Matrix functions for the rendering system.
 * Uses original fixed-point (FP12) math for compatibility.
 * SIN/COS now use std::sin/std::cos via MathCommon.h.
 */
#include "pch.h"
#include "pieMatrix.h"
#include "bug.h"
#include "piedef.h"
#include "rendMode.h"

/*
 * Local Definitions
 */

#define MATRIX_MAX 8

static SDMATRIX aMatrixStack[MATRIX_MAX];
SDMATRIX* psMatrix = &aMatrixStack[0];

static SDMATRIX _MATRIX_ID = {FP12_MULTIPLIER, 0, 0, 0, FP12_MULTIPLIER, 0, 0, 0, FP12_MULTIPLIER, 0L, 0L, 0L};
static SDWORD _MATRIX_INDEX;

//*************************************************************************
// Vector operations
//*************************************************************************

void pie_VectorNormalise(iVector* v)
{
    int32 size;
    iVector av;
    
    av.x = pie_ABS(v->x);
    av.y = pie_ABS(v->y);
    av.z = pie_ABS(v->z);
    
    if (av.x >= av.y)
    {
        if (av.x > av.z)
            size = av.x + (av.z >> 2) + (av.y >> 2);
        else
            size = av.z + (av.x >> 2) + (av.y >> 2);
    }
    else
    {
        if (av.y > av.z)
            size = av.y + (av.z >> 2) + (av.x >> 2);
        else
            size = av.z + (av.y >> 2) + (av.x >> 2);
    }
    
    if (size > 0)
    {
        v->x = (v->x << FP12_SHIFT) / size;
        v->y = (v->y << FP12_SHIFT) / size;
        v->z = (v->z << FP12_SHIFT) / size;
    }
}

void pie_SurfaceNormal(iVector* p1, iVector* p2, iVector* p3, iVector* v)
{
    iVector a, b;
    
    a.x = p3->x - p1->x;
    a.y = p3->y - p1->y;
    a.z = p3->z - p1->z;
    pie_VectorNormalise(&a);
    
    b.x = p2->x - p1->x;
    b.y = p2->y - p1->y;
    b.z = p2->z - p1->z;
    pie_VectorNormalise(&b);
    
    v->x = ((a.y * b.z) - (a.z * b.y)) >> FP12_SHIFT;
    v->y = ((a.z * b.x) - (a.x * b.z)) >> FP12_SHIFT;
    v->z = ((a.x * b.y) - (a.y * b.x)) >> FP12_SHIFT;
    pie_VectorNormalise(v);
}


//*************************************************************************
// Matrix functions - using original fixed-point FP12 math
// SIN/COS macros use std::sin/std::cos via MathCommon.h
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
    // Initialize matrix stack
    pie_MatReset();
    
    iV_DEBUG0("pie_MatInit: setup successful (using std::sin/cos)\n");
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
    if (y != 0)
    {
        int cra = COS(y);
        int sra = SIN(y);
        
        int t = ((cra * psMatrix->a) - (sra * psMatrix->g)) >> FP12_SHIFT;
        psMatrix->g = ((sra * psMatrix->a) + (cra * psMatrix->g)) >> FP12_SHIFT;
        psMatrix->a = t;
        
        t = ((cra * psMatrix->b) - (sra * psMatrix->h)) >> FP12_SHIFT;
        psMatrix->h = ((sra * psMatrix->b) + (cra * psMatrix->h)) >> FP12_SHIFT;
        psMatrix->b = t;
        
        t = ((cra * psMatrix->c) - (sra * psMatrix->i)) >> FP12_SHIFT;
        psMatrix->i = ((sra * psMatrix->c) + (cra * psMatrix->i)) >> FP12_SHIFT;
        psMatrix->c = t;
    }
}

void pie_MatRotZ(int z)
{
    if (z != 0)
    {
        int cra = COS(z);
        int sra = SIN(z);
        
        int t = ((cra * psMatrix->a) + (sra * psMatrix->d)) >> FP12_SHIFT;
        psMatrix->d = ((cra * psMatrix->d) - (sra * psMatrix->a)) >> FP12_SHIFT;
        psMatrix->a = t;
        
        t = ((cra * psMatrix->b) + (sra * psMatrix->e)) >> FP12_SHIFT;
        psMatrix->e = ((cra * psMatrix->e) - (sra * psMatrix->b)) >> FP12_SHIFT;
        psMatrix->b = t;
        
        t = ((cra * psMatrix->c) + (sra * psMatrix->f)) >> FP12_SHIFT;
        psMatrix->f = ((cra * psMatrix->f) - (sra * psMatrix->c)) >> FP12_SHIFT;
        psMatrix->c = t;
    }
}

void pie_MatRotX(int x)
{
    if (x != 0)
    {
        int cra = COS(x);
        int sra = SIN(x);
        
        int t = ((cra * psMatrix->d) + (sra * psMatrix->g)) >> FP12_SHIFT;
        psMatrix->g = ((cra * psMatrix->g) - (sra * psMatrix->d)) >> FP12_SHIFT;
        psMatrix->d = t;
        
        t = ((cra * psMatrix->e) + (sra * psMatrix->h)) >> FP12_SHIFT;
        psMatrix->h = ((cra * psMatrix->h) - (sra * psMatrix->e)) >> FP12_SHIFT;
        psMatrix->e = t;
        
        t = ((cra * psMatrix->f) + (sra * psMatrix->i)) >> FP12_SHIFT;
        psMatrix->i = ((cra * psMatrix->i) - (sra * psMatrix->f)) >> FP12_SHIFT;
        psMatrix->f = t;
    }
}

int32 pie_RotProj(iVector* v3d, iPoint* v2d)
{
    int32 x = v3d->x * psMatrix->a + v3d->y * psMatrix->d + v3d->z * psMatrix->g + psMatrix->j;
    int32 y = v3d->x * psMatrix->b + v3d->y * psMatrix->e + v3d->z * psMatrix->h + psMatrix->k;
    int32 z = v3d->x * psMatrix->c + v3d->y * psMatrix->f + v3d->z * psMatrix->i + psMatrix->l;
    
    int32 zz = z >> STRETCHED_Z_SHIFT;
    
    int32 zfx = z >> rendSurface.xpshift;
    int32 zfy = z >> rendSurface.ypshift;
    
    if ((zfx <= 0) || (zfy <= 0))
    {
        v2d->x = LONG_WAY;
        v2d->y = LONG_WAY;
    }
    else if (zz < MIN_STRETCHED_Z)
    {
        v2d->x = LONG_WAY;
        v2d->y = LONG_WAY;
    }
    else
    {
        v2d->x = rendSurface.xcentre + (x / zfx);
        v2d->y = rendSurface.ycentre - (y / zfy);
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




