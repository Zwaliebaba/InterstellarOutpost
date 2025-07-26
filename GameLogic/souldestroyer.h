#ifndef _included_souldestroyer_h
#define _included_souldestroyer_h

#include "entity.h"
#include "fast_darray.h"
#include "globals.h"

#define SOULDESTROYER_MINSEARCHRANGE       200.0
#define SOULDESTROYER_MAXSEARCHRANGE       300.0
#define SOULDESTROYER_DAMAGERANGE          25.0
#define SOULDESTROYER_MAXSPIRITS           50

class SoulDestroyer : public Entity
{
  protected:
    Vector3 m_targetPos;
    Vector3 m_up;
    WorldObjectId m_targetEntity;
    LList<Vector3> m_positionHistory;
    FastDArray<float> m_spirits;

    float m_retargetTimer;
    float m_panic;

    inline static Shape* s_shapeHead[NUM_TEAMS];
    inline static Shape* s_shapeTail[NUM_TEAMS];
    inline static ShapeMarker* s_tailMarker[NUM_TEAMS];

    Vector3 m_spiritPosition[SOULDESTROYER_MAXSPIRITS];

  public:
    static int s_numSoulDestroyers;

  protected:
    bool SearchForRandomPosition();
    bool SearchForTargetEnemy();
    bool SearchForRetreatPosition();

    bool AdvanceToTargetPosition();
    void RecordHistoryPosition();
    bool GetTrailPosition(Vector3& _pos, Vector3& _vel);

    void RenderShapes(float _predictionTime);
    void RenderShapesForPixelEffect(float _predictionTime);
    void RenderSpirit(const Vector3& _pos, float _alpha);
    bool RenderPixelEffect(float _predictionTime) override;

    void Panic(float _time);

  public:
    SoulDestroyer();
    ~SoulDestroyer() override;

    void Begin() override;
    bool Advance(Unit* _unit) override;
    bool ChangeHealth(int _amount, int _damageType = DamageTypeUnresistable) override;
    void Render(float _predictionTime) override;

    void Attack(const Vector3& _pos) override;

    void SetWaypoint(Vector3 _waypoint) override;
};

class Zombie : public WorldObject
{
  public:
    Vector3 m_front;
    Vector3 m_up;
    float m_life;

    Vector3 m_hover;
    float m_positionOffset;                       // Used to make them float around a bit
    float m_xaxisRate;
    float m_yaxisRate;
    float m_zaxisRate;

    Zombie();

    bool Advance() override;
    void Render(float _predictionTime) override;
};

#endif
