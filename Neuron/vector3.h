#ifndef VECTOR3_H
#define VECTOR3_H

#include "math_utils.h"
#include "vector2.h"

class Vector3;

extern const Vector3 g_upVector;
extern const Vector3 g_zeroVector;

// C++ does not specify the order of evaluation for a method with multiple arguments,
// which includes constructors. But for frand() and sfrand() to stay synchronized
// we need to guarantee order, and the Vector3 constructor often takes arguments
// wrapped in frand() and sfrand() calls.
//
// The solution is the FRAND and SFRAND classes, which we use as markers to indicate
// that the Vector3 constructor should invoke frand() or sfrand() on behalf of the
// caller, in a left-to-right order.
#ifdef TRACK_SYNC_RAND
#define FRAND(x) RandomFloat(x, __FILE__, __LINE__)
#define SFRAND(x) SymmetricRandomFloat(x, __FILE__, __LINE__)
#else
	#define FRAND(x) RandomFloat(x)
	#define SFRAND(x) SymmetricRandomFloat(x)
#endif

struct RandomFloat
{
  float v;
  const char* file;
  int line;

  RandomFloat(float _v, const char* _file = nullptr, int _line = 0)
  {
#ifdef TRACK_SYNC_RAND
    file = _file;
    line = _line;
#endif
    v = _v;
  }
};

struct SymmetricRandomFloat
{
  float v;
  const char* file;
  int line;

  SymmetricRandomFloat(float _v, const char* _file = nullptr, int _line = 0)
  {
#ifdef TRACK_SYNC_RAND
    file = _file;
    line = _line;
#endif
    v = _v;
  }
};

float FromRand(const RandomFloat& frandWrapper);
float FromRand(const SymmetricRandomFloat& sfrandWrapper);
inline float FromRand(const float d) { return d; }

class Vector3
{
  bool Compare(const Vector3& b) const { return (NearlyEquals(x, b.x) && NearlyEquals(y, b.y) && NearlyEquals(z, b.z)); }

  public:
    float x, y, z;

    // *** Constructors ***
    Vector3()
      : x(0.0f),
        y(0.0f),
        z(0.0f) {}

    Vector3(float _x, float _y, float _z)
      : x(_x),
        y(_y),
        z(_z) {}

    Vector3(const Vector2& _b)
      : x(_b.x),
        y(0.0f),
        z(_b.y) {}

    template <class X, class Y, class Z>
    Vector3(X _x, Y _y, Z _z)
    {
      x = FromRand(_x);
      y = FromRand(_y);
      z = FromRand(_z);
    }

    Vector3(XMVECTOR _v)
      : x(XMVectorGetX(_v)),
        y(XMVectorGetY(_v)),
        z(XMVectorGetZ(_v)) {}

    void Zero() { x = y = z = 0.0; }

    void Set(float _x, float _y, float _z)
    {
      x = _x;
      y = _y;
      z = _z;
    }

    template <class X, class Y, class Z>
    void Set(X _x, Y _y, Z _z)
    {
      x = FromRand(_x);
      y = FromRand(_y);
      z = FromRand(_z);
    }

    Vector3 operator ^(const Vector3& b) const { return Vector3(y * b.z - z * b.y, z * b.x - x * b.z, x * b.y - y * b.x); }

    float operator *(const Vector3& b) const { return x * b.x + y * b.y + z * b.z; }

    Vector3 operator -() const { return Vector3(-x, -y, -z); }

    Vector3 operator +(const Vector3& b) const { return Vector3(x + b.x, y + b.y, z + b.z); }

    Vector3 operator -(const Vector3& b) const { return Vector3(x - b.x, y - b.y, z - b.z); }

    Vector3 operator *(const float b) const { return Vector3(x * b, y * b, z * b); }

    Vector3 operator /(const float b) const
    {
      float multiplier = 1.0 / b;
      return Vector3(x * multiplier, y * multiplier, z * multiplier);
    }

    const Vector3& operator =(const Vector3& b)
    {
      x = b.x;
      y = b.y;
      z = b.z;
      return *this;
    }

    const Vector3& operator *=(const float b)
    {
      x *= b;
      y *= b;
      z *= b;
      return *this;
    }

    const Vector3& operator /=(const float b)
    {
      float multiplier = 1.0 / b;
      x *= multiplier;
      y *= multiplier;
      z *= multiplier;
      return *this;
    }

    const Vector3& operator +=(const Vector3& b)
    {
      x += b.x;
      y += b.y;
      z += b.z;
      return *this;
    }

    const Vector3& operator -=(const Vector3& b)
    {
      x -= b.x;
      y -= b.y;
      z -= b.z;
      return *this;
    }

    const Vector3& Normalise()
    {
      // volatile for sync
      volatile float lenSqrd = x * x + y * y + z * z;

      // Make sure lenSqrd not too small, otherwise +/- INF results
      if (lenSqrd > 0.0000000001)
      {
        float invLen = 1.0 / sqrt(lenSqrd);
        x *= invLen;
        y *= invLen;
        z *= invLen;
      }
      else
      {
        x = y = 0.0;
        z = 1.0;
      }

      return *this;
    }

    const Vector3& SetLength(float _len)
    {
      float mag = Mag();
      if (NearlyEquals(mag, 0.0f))
      {
        x = _len;
        return *this;
      }

      float scaler = _len / mag;
      *this *= scaler;
      return *this;
    }

    XM_CALLCONV operator XMVECTOR() const { return XMVectorSet(x, y, z, 0.0f); }

    bool operator ==(const Vector3& b) const;		// Uses FLT_EPSILON
    bool operator !=(const Vector3& b) const;		// Uses FLT_EPSILON

    void RotateAroundX(float _angle);
    void RotateAroundY(float _angle);
    void RotateAroundZ(float _angle);
    void FastRotateAround(const Vector3& _norm, float _angle);
    void RotateAround(const Vector3& _norm);

    float Mag() const { return sqrt(x * x + y * y + z * z); }

    float MagSquared() const { return x * x + y * y + z * z; }

    void HorizontalAndNormalise()
    {
      y = 0.0;
      float invLength = 1.0 / sqrt(x * x + z * z);
      x *= invLength;
      z *= invLength;
    }

    float* GetData() { return &x; }

    const float* GetDataConst() const { return &x; }
};

// Operator * between float and Vector3
inline Vector3 operator *(float _scale, const Vector3& _v) { return _v * _scale; }

#endif
