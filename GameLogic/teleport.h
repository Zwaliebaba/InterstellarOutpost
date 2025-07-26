#ifndef _included_teleport_h
#define _included_teleport_h

#include "vector3.h"

#include "building.h"

class Entity;

struct TeleportMap
{
  int m_teamId;
  int m_fromUnitId;
  int m_toUnitId;
};

class Teleport : public Building
{
  protected:
    float m_timeSync;
    float m_sendPeriod;                                   // Minimum time between sends
    static LList<TeleportMap> m_teleportMap;               // Maps units going in onto units comingout

    ShapeMarker* m_entrance;

    void RenderSpirit(const Vector3& _pos, int _teamId);

  public:
    LList<WorldObjectId> m_inTransit;                         // Entities on the move

    Teleport();

    void SetShape(Shape* _shape) override;

    bool Advance() override;
    void RenderAlphas(float predictionTime) override;

    void EnterTeleport(WorldObjectId _id, bool _relay = false);      // Relay=true means i've entered directly from another teleport

    bool IsInView() override;

    virtual bool Connected();
    virtual bool ReadyToSend();

    virtual bool GetEntrance(Vector3& _pos, Vector3& _front);
    virtual bool GetExit(Vector3& _pos, Vector3& _front);

    virtual Vector3 GetStartPoint();
    virtual Vector3 GetEndPoint();

    virtual bool UpdateEntityInTransit(Entity* _entity);      // Returns true (remove me) or false (still inside)
};

#endif
