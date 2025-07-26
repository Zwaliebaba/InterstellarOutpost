#ifndef _included_dustball_h
#define _included_dustball_h

#include "worldobject.h"

class DustBall : public WorldObject
{
  public:
    float m_size;

    static Vector3 s_vortexPos;
    static float s_vortexTimer;

    DustBall();

    bool Advance() override;
    void Render(float _predictionTime) override;
};

#endif
