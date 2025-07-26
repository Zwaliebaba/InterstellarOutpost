#ifndef _included_unit_h
#define _included_unit_h

#include "entity.h"
#include "slice_darray.h"
#include "vector3.h"

class AI;

class Unit
{
  protected:
    Vector3 m_wayPoint;

    float m_aiTimer;

  public:
    int m_routeId;
    int m_routeWayPointId;
    int m_teamId;
    int m_unitId;
    int m_troopType;
    SliceDArray<Entity*> m_entities;

    Vector3 m_centrePos;
    Vector3 m_vel;
    float m_radius;

    Vector3 m_targetDir;

    float m_attackAccumulator;                // Used to regulate fire rate

    static float* s_offsets;

    enum
    {
      FormationRectangle,
      FormationAirstrike,
      NumFormations
    };

    Vector3 GetWayPoint();
    virtual void SetWayPoint(const Vector3& _pos);
    Vector3 GetFormationOffset(int _formation, int _index);
    Vector3 GetOffset(int _formation, int _index);  // Takes into account formation AND obstructions

  protected:
    Vector3 m_accumulatedCentre;
    float m_accumulatedRadiusSquared;
    int m_numAccumulated;

  public:
    Unit(int troopType, int teamId, int unitId, int numEntities, const Vector3& _pos);
    virtual ~Unit();

    virtual void Begin();
    virtual bool Advance(int _slice);
    virtual void Attack(Vector3 pos, bool withGrenade);
    virtual void AdvanceEntities(int _slice);
    virtual void Render(float _predictionTime);

    virtual bool IsInView();

    virtual void RunAI(AI* _ai);

    Entity* NewEntity(int* _index);
    int AddEntity(Entity* _entity);
    void RemoveEntity(int _index, float _posX, float _posZ);
    int NumEntities();
    int NumAliveEntities();                                 // Does not count entities still in the unit, but their m_dead=true
    void UpdateEntityPosition(Vector3 pos, float _radius);
    void RecalculateOffsets();

    virtual bool IsSelectable();

    void FollowRoute();

    virtual void DirectControl(const TeamControls& _teamControls);

    Entity* RayHit(const Vector3& _rayStart, const Vector3& _rayDir);
};

#endif
