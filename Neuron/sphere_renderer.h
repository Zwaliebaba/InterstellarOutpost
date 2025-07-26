#ifndef SPHERE_RENDERER_H
#define SPHERE_RENDERER_H

#include "vector3.h"

class Triangle
{
  public:
    Vector3 m_corner[3];

    Triangle() {}
    Triangle(const Vector3& c1, const Vector3& c2, const Vector3& c3);
};

class Sphere
{
  public:
    static bool s_regenerateDisplayList;

    Sphere();
    void Render(const Vector3& pos, float radius);
    void RenderFilled(const Vector3& pos, float radius);
    void RenderLong();

    void GenerateDisplayList();

  private:
    Triangle m_topLevelTriangle[20];
    int m_displayListId;

    void ConsiderTriangle(int level, const Vector3& a, const Vector3& b, const Vector3& c);
};

#endif
