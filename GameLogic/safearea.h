#ifndef _included_safearea_h
#define _included_safearea_h

#include "building.h"

class SafeArea : public Building
{
  public:
    float m_size;
    int m_entitiesRequired;
    int m_entityTypeRequired;

    float m_recountTimer;
    int m_entitiesCounted;

    SafeArea();

    void Initialise(Building* _template) override;
    bool Advance() override;
    void Render(float predictionTime) override;

    bool DoesSphereHit(const Vector3& _pos, float _radius) override;
    bool DoesShapeHit(Shape* _shape, Matrix34 _transform) override;
    bool DoesRayHit(const Vector3& _rayStart, const Vector3& _rayDir, float _rayLen = 1e10, Vector3* _pos = nullptr,
                    Vector3* _norm = nullptr) override;

    void GetObjectiveCounter(UnicodeString& _dest) override;

    void Read(TextReader* _in, bool _dynamic) override;
    void Write(TextWriter* _out) override;
};

#endif
