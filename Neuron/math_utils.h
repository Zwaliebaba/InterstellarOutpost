#ifndef MATHUTILS_H
#define MATHUTILS_H

#include <stdlib.h>

class Vector3;
class Vector2;
class Matrix34;
class Plane;

#ifdef M_PI
#undef M_PI
#endif
#define M_PI 3.1415926535897932384626

#define sign(a)				((a) < 0 ? -1 : 1)
#define signf(a)			((a) < 0.0 ? -1.0 : 1.0f)

// Performs fast float to int conversion. It may round up or down, depending on
// the current CPU rounding mode - so DON'T USE IT if you want repeatable results
//#ifdef _DEBUG
#define Round(a) (int)(a)
//#else
//	#define Round(a) RoundFunc(a)
//	inline int RoundFunc(float a) 
//	{
//		int retval;
//
//		__asm
//		{
//			fld a
//	//		fist retval
//			fistp retval
//		}
//
//		return retval;
//	}
//#endif

#define clamp(a, low, high)	if (a>high) a = high; else if (a<low) a = low;

#define NearlyEquals(a, b)	(fabs((a) - (b)) < 1e-6 ? 1 : 0)

float Log2(float x);

#define ASSERT_FLOAT_IS_SANE(x) \
	DEBUG_ASSERT((x + 1.0f) != x);
#define ASSERT_VECTOR3_IS_SANE(v) \
	ASSERT_FLOAT_IS_SANE((v).x) \
	ASSERT_FLOAT_IS_SANE((v).y) \
	ASSERT_FLOAT_IS_SANE((v).z)

// Imagine that you have a stationary object that you want to move from
// A to B in _duration. This function helps you do that with linear acceleration
// to the midpoint, then linear deceleration to the end point. It returns the
// fractional distance along the route. Used in the camera MoveToTarget routine.
float RampUpAndDown(float _startTime, float _duration, float _timeNow);

// nearestPowerOfTwo used for backwards compat. with older g-cards that don't
// support non-power-of-two textures.
bool RequirePowerOfTwoTextures();
bool RequireSquareTextures();
unsigned nearestPowerOfTwo(unsigned _x);

// **********************
// General Geometry Utils
// **********************

void GetPlaneMatrix(const Vector3& t1, const Vector3& t2, const Vector3& t3, Matrix34* mat);
float ProjectPointOntoPlane(const Vector3& point, const Matrix34& planeMat, Vector3* result);
void ConvertWorldSpaceIntoPlaneSpace(const Vector3& point, const Matrix34& plane, Vector2* result);
void ConvertPlaneSpaceIntoWorldSpace(const Vector2& point, const Matrix34& plane, Vector3* result);
float CalcTriArea(const Vector2& t1, const Vector2& t2, const Vector2& t3);

// *********************
// 2D Intersection Tests
// *********************

bool IsPointInTriangle(const Vector2& pos, const Vector2& t1, const Vector2& t2, const Vector2& t3);
float PointSegDist2D(const Vector2& p,	// Point
                     const Vector2& l0, const Vector2& l1, // Line seg
                     Vector2* result = nullptr);
bool SegRayIntersection2D(const Vector2& _lineStart, const Vector2& _lineEnd, const Vector2& _rayStart, const Vector2& _rayDir,
                          Vector2* _result = nullptr);

// *********************
// 3D Intersection Tests
// *********************

float RayRayDist(const Vector3& a, const Vector3& aDir, const Vector3& b, const Vector3& bDir, Vector3* posOnA = nullptr,
                 Vector3* posOnB = nullptr);

float RaySegDist(const Vector3& pointOnLine, const Vector3& lineDir, const Vector3& segStart, const Vector3& segEnd,
                 Vector3* posOnRay = nullptr, Vector3* posInSeg = nullptr);

bool RayTriIntersection(const Vector3& orig, const Vector3& dir, const Vector3& vert0, const Vector3& vert1, const Vector3& vert2,
                        float _rayLen = 1e10, Vector3* result = nullptr);

int RayPlaneIntersection(const Vector3& pOnLine, const Vector3& lineDir, const Plane& plane, Vector3* intersectionPoint = nullptr);
//bool RayPlaneIntersection       (Vector3 const &rayStart, Vector3 const &rayDir,
//                                  Vector3 const &planePos, Vector3 const &planeNormal,
//						         float _rayLen=1e10, Vector3 *pos=NULL );

bool RaySphereIntersection(const Vector3& rayStart, const Vector3& rayDir, const Vector3& spherePos, float sphereRadius,
                           float _rayLen = 1e10, Vector3* pos = nullptr, Vector3* normal = nullptr);

bool SphereSphereIntersection(const Vector3& _sphere1Pos, float _sphere1Radius, const Vector3& _sphere2Pos, float _sphere2Radius);

bool SphereTriangleIntersection(const Vector3& sphereCentre, float sphereRadius, const Vector3& t1, const Vector3& t2,
                                const Vector3& t3);

bool TriTriIntersection(const Vector3& v0, const Vector3& v1, const Vector3& v2, const Vector3& u0, const Vector3& u1,
                        const Vector3& u2);

#endif
