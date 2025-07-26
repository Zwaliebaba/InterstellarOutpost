#ifndef _included_statue_h
#define _included_statue_h

/*
 *      All objects for Capture the Statue
 *
 */

#include "carryablebuilding.h"

class AITarget;

class Statue : public CarryableBuilding
{
  public:
    AITarget* m_aiTarget;

  protected:
    float m_waypointCheck;
    bool m_renderSpecial;

  public:
    Statue();

    void Initialize(Building* _template) override;

    bool Advance() override;
    void Render(float _predictionTime) override;

    void Destroy();
    void ExplodeShape(float _fraction);
};

#endif
