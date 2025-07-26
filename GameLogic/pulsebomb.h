#ifndef _included_pulsebomb_h
#define _included_pulsebomb_h

#include "building.h"

class PulseBomb : public Building
{
  public:
    bool m_active;
    float m_scale;
    float m_detonateTime;
    float m_startTime;

    LList<int> m_links;

    bool m_oneMinuteWarning;

    static int s_pulseBombs[NUM_TEAMS];
    static float s_defaultTime;

    PulseBomb();
    ~PulseBomb() override;

    bool Advance() override;

    void Render(float _predictionTime) override;
    void RenderAlphas(float _predictionTime) override;
    void RenderCountdown(float _predictionTime);

    void Initialise(Building* _template) override;
    void SetDetail(int _detail) override;

    void Destroy();
    void ExplodeShape(float _fraction);

    void SetBuildingLink(int _buildingId) override;

    void Read(TextReader* _in, bool _dynamic) override;
    void Write(TextWriter* _out) override;

    bool DoesSphereHit(const Vector3& _pos, float _radius) override;
    bool DoesShapeHit(Shape* _shape, Matrix34 _transform) override;
    bool DoesRayHit(const Vector3& _rayStart, const Vector3& _rayDir, float _rayLen = 1e10, Vector3* _pos = nullptr,
                    Vector3* _norm = nullptr) override;
};

#endif
