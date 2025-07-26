#ifndef _included_jumppad_h
#define _included_jumppad_h

#include "llist.h"

#include "building.h"

class JumpPad : public Building
{
  public:
    float m_force;
    float m_angle;

  protected:
    float m_launchTimer;

  public:
    JumpPad();
    void Initialize(Building* _template) override;

    bool Advance() override;
    void Render(float _predictionTime) override;
    void RenderAlphas(float _predictionTime) override;

    void Read(TextReader* _in, bool _dynamic) override;
    void Write(TextWriter* _out) override;

    bool DoesSphereHit(const Vector3& _pos, float _radius) override;
    bool DoesShapeHit(Shape* _shape, Matrix34 _transform) override;
    bool DoesRayHit(const Vector3& _rayStart, const Vector3& _rayDir, float _rayLen = 1e10, Vector3* _pos = nullptr,
                    Vector3* _norm = nullptr) override;
};

#endif
