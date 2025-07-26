#ifndef INCLUDED_PLANE_H
#define INCLUDED_PLANE_H

#include "vector3.h"

class Plane
{
  public:
    Vector3 m_normal;
    float m_distFromOrigin;

    Plane(const Vector3& a, const Vector3& b, const Vector3& c);
    Plane(const Vector3& normal, const Vector3& pointInPlane);
    Plane(const Vector3& normal, float distFromOrigin);
    void GetCartesianDefinition(float* x, float* y, float* z, float* d) const;
};

#endif
