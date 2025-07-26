#ifndef _included_nuke_h
#define _included_nuke_h

#include "entity.h"

class Nuke : public Entity
{
  protected:
    float m_totalDistance;

    LList<Vector3*> m_history;
    float m_historyTimer;

    bool m_exploded;
    bool m_launched;
    bool m_armed;

    float m_casualtyMessageTimer;
    int m_numDeaths;

    Vector3 m_subPos;
    Vector3 m_subVel;
    float m_subTimer;

    float m_launchTimer;

  public:
    Vector3 m_targetPos;
    bool m_renderMarker;

  protected:
    void RenderHistory(float _predictionTime);
    void RenderDeaths();
    void RenderSub(float _predictionTime);
    void RenderGroundMarker();

  public:
    Nuke();
    ~Nuke() override;

    void Begin() override;

    bool Advance(Unit* _unit) override;
    bool AdvanceToTarget();
    bool AdvanceLaunched();
    bool AdvanceSub();

    void Render(float _predictionTime) override;

    void Launch();
};

#endif
