#pragma once

#include "vector3.h"

class Triangle
{
  public:
    Vector3 m_corner[3];

    Triangle() {}

    Triangle(const Vector3& c1, const Vector3& c2, const Vector3& c3)
    {
      m_corner[0] = c1;
      m_corner[1] = c2;
      m_corner[2] = c3;
    }
};
