#ifndef _included_randomiser_h
#define _included_randomiser_h

#include "worldobject.h"

class Randomiser : public WorldObject
{
  protected:
    float m_timer;
    float m_life;

  public:
    Randomiser();

    bool Advance() override;
    void Render(float _predictionTime) override;
};

#endif
