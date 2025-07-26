#ifndef _included_anthill_h
#define _included_anthill_h

#include "building.h"

#define ANTHILL_SEARCHRANGE     400.0

class TextWriter;

struct AntObjective
{
  Vector3 m_pos;
  WorldObjectId m_targetId;
  int m_numToSend;
};

class AntHill : public Building
{
  protected:
    LList<AntObjective*> m_objectives;

    float m_objectiveTimer;
    float m_spawnTimer;
    float m_eggConvertTimer;
    int m_health;
    int m_unitId;
    int m_populationLock;
    bool m_renderDamaged;
    int m_antInsideCheck;

    bool SearchingArea(Vector3 _pos);
    bool TargettedEntity(WorldObjectId _id);

    bool SearchForSpirits(Vector3& _pos);
    bool SearchForDarwinians(Vector3& _pos, WorldObjectId& _id);
    bool SearchForEnemies(Vector3& _pos, WorldObjectId& _id);

    bool SearchForScoutArea(Vector3& _pos);

    bool PopulationLocked();

    void SpawnAnt(Vector3& waypoint, WorldObjectId targetId);

  public:
    int m_numAntsInside;
    int m_numSpiritsInside;

    AntHill();
    ~AntHill() override;

    void Initialise(Building* _template) override;

    bool Advance() override;
    void Render(float _predictionTime) override;
    void Damage(float _damage) override;
    void Destroy(float _intensity) override;

    void Burn();

    void Read(TextReader* _in, bool _dynamic) override;
    void Write(TextWriter* _out) override;
};

#endif
