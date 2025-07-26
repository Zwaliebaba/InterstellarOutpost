#ifndef _included_portal_h
#define _included_portal_h

#include "building.h"
#include "worldobject.h"

#define NUM_TENTACLES 6

class Portal : public Building
{
  public:
    enum
    {
      SummonStateInactive,            // no final summon yet
      SummonStateLoweringPortal,      // the portal is lowering to the ground
      SummonStatePortalExpand,        // The portal is expanding
      SummonStateThrash,              // the tentacles are at full size and thrasing around
      SummonStateExplode,              // the portal explodes, killing the entire team
      SummonStateCoolDown,            // explosions done, so wait a little while then eliminate the team
      SummonStateFinished             // the end, nothing else
    };

    int m_finalSummonState;
    float m_portalRadius;

  protected:
    float m_explosionTimer;
    Vector3 m_portalCentre;

    void AdvanceFinalSummon();

    void AdvanceStateLowering();
    void AdvanceStateExpanding();
    void AdvanceStateThrashing();
    void AdvanceStateExploding();
    void AdvanceStateCooldown();

    void RenderExplosionBuildup(float _predictionTime);
    void RenderBeam();

  public:
    Portal();

    bool Advance() override;
    void RenderAlphas(float _predictionTime) override;
    static void RenderBeam(Vector3 _from, Vector3 _to);

    void SpecialSummon(int _teamId);

    Vector3 GetPortalCenter();

    bool DoesSphereHit(const Vector3& _pos, float _radius) override;
    bool DoesShapeHit(Shape* _shape, Matrix34 _transform) override;
    bool DoesRayHit(const Vector3& _rayStart, const Vector3& _rayDir, float _rayLen = 1e10, Vector3* _pos = nullptr,
                    Vector3* _norm = nullptr) override;
};

#endif
