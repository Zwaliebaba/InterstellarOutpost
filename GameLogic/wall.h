#ifndef _included_wall_h
#define _included_wall_h

#include "building.h"

class Wall : public Building
{
  protected:
    float m_damage;
    float m_fallSpeed;
    float m_lastDamageTime;
    float m_scale;

    int m_objectiveLink;
    bool m_registered;

  public:
    Wall();
    void Initialise(Building* _template) override;

    bool Advance() override;
    void Damage(float _damage) override;
    void Render(float _predictionTime) override;

    void SetDetail(int _detail) override;

    void SetBuildingLink(int _buildingId) override;
    int GetBuildingLink() override;

    bool DoesSphereHit(const Vector3& _pos, float _radius) override;
    bool DoesShapeHit(Shape* _shape, Matrix34 _transform) override;
    bool DoesRayHit(const Vector3& _rayStart, const Vector3& _rayDir, float _rayLen = 1e10, Vector3* _pos = nullptr,
                    Vector3* _norm = nullptr) override;

    void Read(TextReader* _in, bool _dynamic) override;
    void Write(TextWriter* _out) override;
};

#endif
