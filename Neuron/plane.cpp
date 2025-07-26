#include "pch.h"

#include "plane.h"
#include "vector3.h"

// *************
//  Class Plane
// *************

// *** Constructors ***

// Three points
Plane::Plane(const Vector3& a, const Vector3& b, const Vector3& c)
{
  Vector3 vectInPlane1 = a - b;
  Vector3 vectInPlane2 = a - c;
  m_normal = vectInPlane1 ^ vectInPlane2;
  m_normal.Normalise();
  m_distFromOrigin = -m_normal * a;
}

// Normal and Point
Plane::Plane(const Vector3& normal, const Vector3& pointInPlane)
  : m_normal(normal) { m_distFromOrigin = normal * pointInPlane; }

// Normal and distance
Plane::Plane(const Vector3& normal, const float distFromOrigin)
  : m_normal(normal),
    m_distFromOrigin(distFromOrigin) {}

// Returns the cartesian definition of the plane in the form:
//   ax + by + cz + d = 0
void Plane::GetCartesianDefinition(float* a, float* b, float* c, float* d) const
{
  *a = m_normal.x;
  *b = m_normal.y;
  *c = m_normal.z;
  *d = m_distFromOrigin;
}
