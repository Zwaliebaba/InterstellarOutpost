#ifndef _included_egg_h
#define _included_egg_h

#include "entity.h"

#define EGG_DORMANTLIFE     120                             // total time alive while unfertilised

class Egg : public Entity
{
  public:
    enum
    {
      StateDormant,
      StateFertilised,
      StateOpen
    };

    int m_state;
    int m_spiritId;
    float m_timer;

    Egg();

    bool ChangeHealth(int _amount, int _damageType = DamageTypeUnresistable) override;

    void Render(float predictionTime) override;
    bool Advance(Unit* _unit) override;
    void Fertilise(int spiritId);
};

#endif
