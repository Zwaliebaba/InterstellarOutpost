#ifndef _included_rocket_h
#define _included_rocket_h

#include "building.h"
//#include "environment.h"

class AITarget;

class FuelBuilding : public Building
{
  protected:
    ShapeMarker* m_fuelMarker;
    static Shape* s_fuelPipe;

  public:
    int m_fuelLink;
    float m_currentLevel;

    FuelBuilding();

    void Initialise(Building* _template) override;

    virtual void ProvideFuel(float _level);

    Vector3 GetFuelPosition();

    FuelBuilding* GetLinkedBuilding();

    bool Advance() override;

    bool IsInView() override;
    void Render(float _predictionTime) override;
    void RenderAlphas(float _predictionTime) override;

    void Read(TextReader* _in, bool _dynamic) override;
    void Write(TextWriter* _out) override;

    int GetBuildingLink() override;
    void SetBuildingLink(int _buildingId) override;

    void Destroy(float _intensity) override;
};

// ============================================================================

class FuelGenerator : public FuelBuilding
{
  protected:
    Shape* m_pump;
    ShapeMarker* m_pumpTip;
    float m_pumpMovement;
    float m_previousPumpPos;

    Vector3 GetPumpPos();

  public:
    float m_surges;

    FuelGenerator();

    void ProvideSurge();

    bool Advance() override;
    void Render(float _predictionTime) override;
    void RenderAlphas(float _predictionTime) override;

    void GetObjectiveCounter(UnicodeString& _dest) override;
};

// ============================================================================

class FuelPipe : public FuelBuilding
{
  public:
    FuelPipe();

    bool Advance() override;
};

// ============================================================================

class FuelStation : public FuelBuilding
{
  protected:
    ShapeMarker* m_entrance;
    AITarget* m_aiTarget;

  public:
    FuelStation();

    void Render(float _predictionTime) override;
    void RenderAlphas(float _predictionTime) override;

    Vector3 GetEntrance();

    bool Advance() override;
    bool IsLoading();
    bool BoardRocket(WorldObjectId id);

    bool PerformDepthSort(Vector3& _CenterPos) override;
};

// ============================================================================

class EscapeRocket : public FuelBuilding
{
  protected:
    ShapeMarker* m_booster;
    ShapeMarker* m_window[3];
    Shape* m_rocketLowRes;
    float m_shadowTimer;
    float m_cameraShake;

    Vector3 m_vel;
    bool m_coloured;
    float m_attackTimer;
    //Environment     m_environment; // reflected environment

    bool m_attackWarning;    // set to true when the under attack warning has been issued, false when damage = 0
    bool m_refueledWarning;
    bool m_countdownWarning;

  public:
    enum
    {
      StateRefueling,
      StateLoading,
      StateIgnition,
      StateReady,
      StateCountdown,
      StateExploding,
      StateFlight,
      NumStates
    };

    int m_state;
    float m_fuel;
    int m_pipeCount;
    int m_passengers;
    float m_countdown;
    float m_damage;
    float m_fuelBeforeExplosion;
    int m_spawnBuildingId;
    bool m_spawnCompleted;
    float m_refuelRate;

  protected:
    void Refuel();
    void SetupSpectacle();
    void SetupAttackers();

    void AdvanceRefueling();
    void AdvanceLoading();
    void AdvanceIgnition();
    void AdvanceReady();
    void AdvanceCountdown();
    void AdvanceFlight();
    void AdvanceExploding();

    void SetupSounds();

  public:
    EscapeRocket();
    ~EscapeRocket() override;

    void Initialise(Building* _template) override;
    bool Advance() override;

    void ProvideFuel(float _level) override;
    bool SafeToLaunch();
    bool BoardRocket(WorldObjectId _id);
    void Damage(float _damage) override;

    bool IsSpectacle();
    bool IsInView() override;

    void Render(float _predictionTime) override;
    void RenderAlphas(float _predictionTime) override;

    void Read(TextReader* _in, bool _dynamic) override;
    void Write(TextWriter* _out) override;

    void GetObjectiveCounter(UnicodeString& _dest) override;

    bool DoesSphereHit(const Vector3& _pos, float _radius) override;
    bool DoesShapeHit(Shape* _shape, Matrix34 _transform) override;
    bool DoesRayHit(const Vector3& _rayStart, const Vector3& _rayDir, float _rayLen = 1e10, Vector3* _pos = nullptr,
                    Vector3* _norm = nullptr) override;        // pos/norm will not always be available

    static int GetStateId(const char* _state);
};

void ConvertFragmentColours(ShapeFragment* _frag, RGBAColour _col);

#endif
