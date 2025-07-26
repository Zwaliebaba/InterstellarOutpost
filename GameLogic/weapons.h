#ifndef _included_weapons_h
#define _included_weapons_h

#include "entity.h"
#include "worldobject.h"

class ThrowableWeapon : public WorldObject
{
  protected:
    Shape* m_shape;
    float m_birthTime;
    float m_force;
    int m_numFlashes;

    Vector3 m_front;
    Vector3 m_up;

    RGBAColour m_colour;

    void TriggerSoundEvent(const char* _event);

  public:
    ThrowableWeapon(int _type, const Vector3& _startPos, const Vector3& _front, float _force);

    void Initialise();
    bool Advance() override;
    void Render(float _predictionTime) override;

    void RemoveForce();
    void ResetForce();

    static float GetMaxForce(int _researchLevel);
    static float GetApproxMaxRange(float _maxForce);
};

// ****************************************************************************
//  Class Grenade
// ****************************************************************************

class Grenade : public ThrowableWeapon
{
  public:
    float m_life;
    float m_power;

    bool m_explodeOnImpact;  // this grenade will not time out, but will explode as soon as it hits the ground
    bool m_collected;        // the grenade has been sucked up by a harvester

    Grenade(const Vector3& _startPos, const Vector3& _front, float _force);
    bool Advance() override;
};

// ****************************************************************************
//  Class AirStrikeMarker
// ****************************************************************************

class AirStrikeMarker : public ThrowableWeapon
{
  public:
    WorldObjectId m_airstrikeUnit;
    bool m_naplamBombers;

    AirStrikeMarker(const Vector3& _startPos, const Vector3& _front, float _force);
    bool Advance() override;
};

// ****************************************************************************
//  Class ControllerGrenade
// ****************************************************************************

class ControllerGrenade : public ThrowableWeapon
{
  public:
    int m_squadTaskId;

    ControllerGrenade(const Vector3& _startPos, const Vector3& _front, float _force);
    bool Advance() override;
};

// ****************************************************************************
//  Class Rocket
// ****************************************************************************

class Rocket : public WorldObject
{
  public:
    unsigned char m_fromTeamId;

    Shape* m_shape;
    float m_timer;
    float m_lifeTime;
    int m_fromBuildingId;
    bool m_firework;

    Vector3 m_target;

    Rocket() {}
    Rocket(Vector3 _startPos, Vector3 _targetPos);

    void Initialise();
    bool Advance() override;
    void Render(float predictionTime) override;

    void Explode();
};

// ****************************************************************************
//  Class Laser
// ****************************************************************************

class Laser : public WorldObject
{
  public:
    unsigned char m_fromTeamId;
    bool m_mindControl;

  protected:
    float m_life;
    bool m_harmless;                 // becomes true after hitting someone
    bool m_bounced;

  public:
    Laser() {}

    virtual void Initialise(float _lifeTime);
    bool Advance() override;
    void Render(float predictionTime) override;
};

// ****************************************************************************
//  Class TurretShell
// ****************************************************************************

class TurretShell : public WorldObject
{
  protected:
    float m_age;
    float m_life;
    bool m_stopRendering;

  public:
    int m_fromBuildingId;

    TurretShell(float _life);

    bool Advance() override;
    void Render(float predictionTime) override;

    void ExplodeShape(float fraction);
};

// ****************************************************************************
//  Class Shockwave
// ****************************************************************************

class Shockwave : public WorldObject
{
  public:
    Shape* m_shape;
    int m_teamId;
    float m_size;
    float m_life;
    int m_fromBuildingId;

    Shockwave(int _teamId, float _size);

    bool Advance() override;
    void Render(float predictionTime) override;
};

// ****************************************************************************
//  Class MuzzleFlash
// ****************************************************************************

class MuzzleFlash : public WorldObject
{
  public:
    Vector3 m_front;
    float m_size;
    float m_life;

    MuzzleFlash();
    MuzzleFlash(const Vector3& _pos, const Vector3& _front, float _size, float _life);

    bool Advance() override;
    void Render(float _predictionTime) override;
};

// ****************************************************************************
//  Class Missile
// ****************************************************************************

class Missile : public WorldObject
{
  protected:
    float m_life;
    LList<Vector3> m_history;
    Shape* m_shape;
    ShapeMarker* m_booster;
    MuzzleFlash m_fire;

  public:
    WorldObjectId m_tankId;                   // Who fired me
    Vector3 m_front;
    Vector3 m_up;
    Vector3 m_target;

    Missile();

    bool Advance() override;
    bool AdvanceToTargetPosition(const Vector3& _pos);
    void Explode();
    void Render(float _predictionTime) override;
};

class Fireball : public WorldObject
{
  public:
    float m_life;
    float m_radius;
    bool m_createdParticles;

    int m_fromBuildingId;

    LList<int> m_damaged;  // maintains a list of damaged darwinians to make sure it doesnt cause damage more than once

    Fireball();
    bool Advance() override;
    bool Damaged(int _darwinianId);
};

class PulseWave : public WorldObject
{
  public:
    static PulseWave* s_pulseWave;

    float m_radius;
    float m_birthTime;

    PulseWave();
    ~PulseWave() override;
    bool Advance() override;
    void Render(float _predictionTime) override;
};

class LandMine : public WorldObject
{
  public:
    Shape* m_shape;
    Vector3 m_front;
    Vector3 m_up;

    LandMine();
    bool Advance() override;
    void Render(float _predictionTime) override;
};

class FlameGrenade : public Grenade
{
  public:
    FlameGrenade(const Vector3& _startPos, const Vector3& _front, float _force);
    bool Advance() override;
};

class TurretEmptyShell : public WorldObject
{
  public:
    Shape* m_shape;
    Vector3 m_front;
    Vector3 m_up;
    float m_force;

    TurretEmptyShell(const Vector3& pos, const Vector3& front, const Vector3& vel);

    bool Advance() override;
    void Render(float _predictionTime) override;
};

#endif
