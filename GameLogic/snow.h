#ifndef _included_snow_h
#define _included_snow_h

#include "worldobject.h"

class Snow : public WorldObject
{
  protected:
    float m_timeSync;
    float m_positionOffset;                       // Used to make them float around a bit
    float m_xaxisRate;
    float m_yaxisRate;
    float m_zaxisRate;

  public:
    Vector3 m_hover;

    Snow();

    bool Advance() override;
    void Render(float _predictionTime) override;

    float GetLife();                        // Returns 0.0-1.0 (0.0=dead, 1.0=alive)
};

#endif
