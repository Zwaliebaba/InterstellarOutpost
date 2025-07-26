#ifndef MATRIX33_H
#define MATRIX33_H

#include "stdlib.h"	// For "NULL"
#include "vector3.h"

class Matrix33
{
  public:
    Vector3 r, u, f;

    static float m_openGLFormat[16];

    // Constructors
    Matrix33();
    Matrix33(int _ignored);
    Matrix33(const Matrix33& _other);
    Matrix33(const Vector3& _r, const Vector3& _u, const Vector3& _f);
    Matrix33(float _yaw, float _dive, float _roll);
    inline Matrix33(float _rx, float _ry, float _rz, float _ux, float _uy, float _uz, float _fx, float _fy, float _fz);

    void OrientRU(const Vector3& _r, const Vector3& _u);
    void OrientRF(const Vector3& _r, const Vector3& _f);
    void OrientUF(const Vector3& _u, const Vector3& _f);
    void OrientUR(const Vector3& _u, const Vector3& _r);
    void OrientFR(const Vector3& _f, const Vector3& _r);
    void OrientFU(const Vector3& _f, const Vector3& _u);
    const Matrix33& RotateAroundR(float angle);
    const Matrix33& RotateAroundU(float angle);
    const Matrix33& RotateAroundF(float angle);
    const Matrix33& RotateAroundX(float angle);
    const Matrix33& RotateAroundY(float angle);
    const Matrix33& RotateAroundZ(float angle);
    const Matrix33& RotateAround(const Vector3& _rotationAxis);
    const Matrix33& RotateAround(const Vector3& _norm, float _angle);
    const Matrix33& FastRotateAround(const Vector3& _norm, float _angle);
    const Matrix33& Transpose();
    const Matrix33& Invert();
    Vector3 DecomposeToYDR() const;	//x = dive, y = yaw, z = roll
    void DecomposeToYDR(float* _y, float* _d, float* _r) const;
    void SetToIdentity();
    void Normalise();

    Vector3 InverseMultiplyVector(const Vector3&) const;

    void OutputToDebugStream();
    float* ConvertToOpenGLFormat(const Vector3* _pos = nullptr);

    // Operators
    const Matrix33& operator =(const Matrix33& _o);
    const Matrix33& operator *=(const Matrix33& _o);
    Matrix33 operator *(const Matrix33& b) const;
};

// Operator * between matrix33 and vector3
inline Vector3 operator *(const Matrix33& _m, const Vector3& _v)
{
  return Vector3(_m.r.x * _v.x + _m.r.y * _v.y + _m.r.z * _v.z, _m.u.x * _v.x + _m.u.y * _v.y + _m.u.z * _v.z,
                 _m.f.x * _v.x + _m.f.y * _v.y + _m.f.z * _v.z);
}

// Operator * between vector3 and matrix33
inline Vector3 operator *(const Vector3& _v, const Matrix33& _m)
{
  return Vector3(_m.r.x * _v.x + _m.r.y * _v.y + _m.r.z * _v.z, _m.u.x * _v.x + _m.u.y * _v.y + _m.u.z * _v.z,
                 _m.f.x * _v.x + _m.f.y * _v.y + _m.f.z * _v.z);
}

#endif
