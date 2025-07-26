#ifndef _included_triffid_h
#define _included_triffid_h

#include "building.h"

class Triffid : public Building
{
  protected:
    ShapeMarker* m_launchPoint;
    ShapeMarker* m_stem;
    float m_timerSync;
    float m_damage;
    bool m_triggered;
    float m_triggerTimer;
    bool m_renderDamaged;

    int m_numEggs;

  public:
    enum
    {
      SpawnVirii,
      SpawnCentipede,
      SpawnSpider,
      SpawnSpirits,
      SpawnEggs,
      SpawnTriffidEggs,
      SpawnAnts,
      SpawnSporeGenerator,
      SpawnSoulDestroyer,
      SpawnDarwinians,
      NumSpawnTypes
    };

    bool m_spawn[NumSpawnTypes];
    float m_size;
    float m_reloadTime;
    float m_pitch;
    float m_force;
    float m_variance;                 // Horizontal 

    int m_useTrigger;               // Num enemies required to trigger
    Vector3 m_triggerLocation;          // Offset from m_pos
    float m_triggerRadius;

    Matrix34 GetHead(float _predictionTime);                 // So to speak

    Triffid();

    void Initialize(Building* _template) override;
    bool Advance() override;
    void Launch();
    void Render(float _predictionTime) override;
    void RenderAlphas(float _predictionTime) override;

    void Damage(float _damage) override;

    bool DoesRayHit(const Vector3& _rayStart, const Vector3& _rayDir, float _rayLen = 1e10, Vector3* _pos = nullptr,
                    Vector3* _norm = nullptr) override;

    static const char* GetSpawnName(int _spawnType);
    static void GetSpawnNameTranslated(int _spawnType, UnicodeString& _dest);

    void Read(TextReader* _in, bool _dynamic) override;
    void Write(TextWriter* _out) override;
};

// ============================================================================
// Triffid Egg

#define TRIFFIDEGG_BOUNCEFRICTION 0.65

class TriffidEgg : public Entity
{
  protected:
    Vector3 m_up;
    float m_force;
    float m_timerSync;
    float m_life;

  public:
    float m_size;
    int m_spawnType;
    Vector3 m_spawnPoint;
    float m_spawnRange;

    TriffidEgg();
    void Begin() override;

    bool ChangeHealth(int _amount, int _damageType) override;
    void Spawn();
    bool Advance(Unit* _unit) override;
    void Render(float _predictionTime) override;
    bool RenderPixelEffect(float _predictionTime) override;

    void ResetTimer();
    void SetTimer(float _time);
};

#endif
