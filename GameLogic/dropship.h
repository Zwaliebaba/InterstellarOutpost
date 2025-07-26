#ifndef _included_dropship_h
#define _included_dropship_h

#include "entity.h"
#include "worldobject.h"

class DropShip : public Entity
{
  public:
    enum
    {
      DropShipStateArriving,
      DropShipStateDropping,
      DropShipStateLeaving
    };

    Vector3 m_waypoint;
    int m_state;
    int m_numPassengers;
    float m_scale;
    float m_speed;
    WorldObjectId m_lastDrop;

    DropShip();

    bool Advance(Unit* _unit) override;
    void Render(float _predictionTime) override;
    void RenderBeam(float _predictionTime);

    void SetWaypoint(Vector3 _waypoint) override;
    bool AdvanceToTargetPos();

    bool ChangeHealth(int _amount, int _damageType = DamageTypeUnresistable) override;
};

#endif
