#ifndef _included_wallbuster_h
#define _included_wallbuster_h

/*
 *      Carryable Explosive designed to destroy walls
 *
 */

#include "carryablebuilding.h"

class AITarget;
class AI;

class WallBuster : public CarryableBuilding
{
  public:
    AITarget* m_aiTarget;

  protected:
    float m_destructTimer;
    float m_waypointCheck;

  public:
    WallBuster();

    void Initialize(Building* _template) override;

    bool Advance() override;
    void Render(float _predictionTime) override;

    void Destroy();
    void ExplodeShape(float _fraction);
    void BreakWalls();

    void RunAI(AI* _ai);
};

#endif
