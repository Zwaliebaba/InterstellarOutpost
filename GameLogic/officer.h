#ifndef _included_officer_h
#define _included_officer_h

#include "entity.h"
#include "flag.h"

#include "darray.h"

#define OFFICER_ATTACKRANGE     10.0
#define OFFICER_ABSORBRANGE     10.0

class OfficerFormation
{
  public:
    int m_entityUniqueId;
    float m_timer;
};

class Officer : public Entity
{
  public:
    enum
    {
      StateIdle,
      StateToWaypoint,
      StateGivingOrders
    };

    enum
    {
      OrderNone,
      OrderPrepareGoto,
      OrderGoto,
      OrderFollow,
      NumOrderTypes
    };

    int m_state;
    Vector3 m_wayPoint;
    int m_wayPointTeleportId;           // Id of teleport we wish to walk into

    Vector3 m_targetFront;                  // used by the ai in formation mode
    bool m_turnToTarget;

    int m_shield;
    bool m_demoted;
    bool m_absorb;
    float m_absorbTimer;
    bool m_noFormations;

    int m_orders;
    Vector3 m_orderPosition;                // Position in the world
    int m_ordersBuildingId;             // Id of target building eg Teleport
    int m_orderRouteId;
    float m_lastOrdersSet;
    float m_lastOrderCreated;

    bool m_formation;
    DArray<OfficerFormation> m_formationEntities;
    bool m_formationAngleSet;

    ShapeMarker* m_flagMarker;
    Flag m_flag;

  protected:
    bool AdvanceIdle();
    bool AdvanceToWaypoint();
    bool AdvanceGivingOrders();
    bool AdvanceToTargetPosition();
    bool AdvanceToTargetPositionInFormation();
    bool SearchForRandomPosition();

    void Absorb();

    void RenderShield(float _predictionTime);
    void RenderSpirit(const Vector3& _pos);

  public:
    Officer();
    ~Officer() override;

    void Begin() override;
    void Render(float _predictionTime) override;
    bool RenderShape(float _predictionTime);
    bool RenderPixelEffect(float _predictionTime) override;
    void RenderFlag(float _predictionTime);

    bool Advance(Unit* _unit) override;

    void RunAI(AI* _ai) override;

    bool ChangeHealth(int _amount, int _damageType = DamageTypeUnresistable) override;

    void SetWaypoint(const Vector3& _wayPoint);
    void SetOrders(const Vector3& _orders, bool directRoute = false);
    //void SetDirectOrders( Vector3 const &_orders ); // orders while in direct control mode - removes Goto command

    bool IsFormationToggle(const Vector3& mousePos);
    void SetFormation(const Vector3& targetPos);

    int GetNextMode();
    int GetPreviousMode();

    void SetNextMode();
    void SetPreviousMode();

    void CancelOrders();
    void SetFollowMode();

    bool IsSelectable() override;

    int GetFormationIndex(int _uniqueId);
    Vector3 GetFormationPosition(int _uniqueId);
    static Vector3 GetFormationPositionFromIndex(const Vector3& pos, int positionIndex, const Vector3& front, int numEntities);

    bool FormationFull();
    bool IsInFormationMode();
    bool IsInFormation(int _uniqueId);
    void RegisterWithFormation(int _uniqueId);

    bool IsThereATeleportClose(const Vector3& _orders);

    void CancelOrderSounds();

    static const char* GetOrderType(int _orderType);

    void CalculateBoundingSphere(Vector3& centre, float& radius);
    char* LogState(const char* _message = nullptr);
};

class OfficerOrders : public WorldObject
{
  public:
    Vector3 m_wayPoint;
    float m_arrivedTimer;

    OfficerOrders();

    bool Advance() override;
    void Render(float _time) override;
};

class MultiwiniaOfficerOrders : public WorldObject
{
  public:
    Vector3 m_wayPoint;
    int m_routeId;
    int m_routeWayPointId;
    float m_arrivedTimer;
    float m_dropArrowTimer;

    MultiwiniaOfficerOrders();

    bool Advance() override;
    void FollowRoute();
    void Render(float _time) override;
};

class OfficerOrderTrail : public WorldObject
{
  public:
    float m_birthTime;
    Vector3 m_front;
    Vector3 m_right;

    OfficerOrderTrail();

    bool Advance() override;
    void Render(float _time) override;
};

#endif
