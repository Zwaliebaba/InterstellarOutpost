#ifndef _included_lightning_h
#define _included_lightning_h

#include "worldobject.h"

class Lightning : public WorldObject
{
  public:
    bool m_striking;
    float m_life;

    Lightning();

    bool Advance() override;
    void Render(float _predictionTime) override;
};

#endif
