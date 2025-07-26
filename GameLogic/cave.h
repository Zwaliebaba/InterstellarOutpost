#ifndef _included_cave_h
#define _included_cave_h

#include "building.h"

class ShapeMarker;

class Cave : public Building
{
  protected:
    int m_troopType;
    int m_unitId;
    float m_spawnTimer;
    bool m_dead;

    ShapeMarker* m_spawnPoint;

  public:
    Cave();

    bool Advance() override;
    void Damage(float _damage) override;
};

#endif
