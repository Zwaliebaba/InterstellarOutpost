#ifndef _included_carryablebuilding_h
#define _included_carryablebuilding_h

#include "building.h"

class CarryableBuilding : public Building
{
  public:
    float m_carryRadius;
    float m_scale;
    int m_numLifters;
    int m_numLiftersThisFrame;
    int m_minLifters;
    int m_maxLifters;
    bool m_lifted;
    float m_recountTimer;

    Vector3 m_waypoint;
    int m_routeId;
    int m_routeWayPointId;

    float m_speedScale;

    Vector3 m_requestedWaypoint;
    int m_requestedRouteId;
    int m_numRequests;

    CarryableBuilding();

    void Initialise(Building* _template) override;
    void SetShape(Shape* _shape) override;

    bool Advance() override;
    bool IsInView() override;
    void Render(float _predictionTime) override;

    void FollowRoute();

    void CalculateOwnership();

    Vector3 GetCarryPosition(int _uniqueId);
    float GetCarryPercentage();

    int* CalculateCollisions(const Vector3& _pos, int& _numCollisions,
                             float& _collisionFactor);         // with other carryable buildings

    virtual void SetWaypoint(const Vector3& _waypoint, int routeId);

    virtual void HandleCollision(float _force);

    bool DoesSphereHit(const Vector3& _pos, float _radius) override;
    bool DoesShapeHit(Shape* _shape, Matrix34 _transform) override;
    bool DoesRayHit(const Vector3& _rayStart, const Vector3& _rayDir, float _rayLen = 1e10, Vector3* _pos = nullptr,
                    Vector3* _norm = nullptr) override;

    float GetSpeedScale();

    static bool IsCarryableBuilding(int _type);
};

#endif
