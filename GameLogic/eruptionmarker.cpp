#include "pch.h"
#include "eruptionmarker.h"
#include "app.h"
#include "main.h"
#include "particle_system.h"
#include "random_number.h"

EruptionMarker::EruptionMarker()
  : Building(),
    m_erupting(false),
    m_timer(0.0f) { m_type = TypeEruptionMarker; }

bool EruptionMarker::Advance()
{
  if (m_erupting)
  {
    m_timer -= SERVER_ADVANCE_PERIOD;
    if (m_timer <= 0.0f)
    {
      m_erupting = false;
      m_timer = 0.0;
    }

    for (int i = 0; i < 10; ++i)
    {
      Vector3 vel = g_upVector;
      vel.x += sfrand();
      vel.z += sfrand();
      vel.SetLength(100.0f);

      float size = 300.0 + frand(200.0f);

      g_app->m_particleSystem->CreateParticle(m_pos, vel, Particle::TypeVolcano, size);
    }
  }
  else
  {
    if (syncrand() % 1000 == 0)
    {
      m_erupting = true;
      m_timer = 3.0 + syncfrand(4.0f);
    }
  }

  return false;
}

void EruptionMarker::RenderAlphas(float _predictionTime) {}

bool EruptionMarker::DoesSphereHit(const Vector3& _pos, float _radius) { return false; }

bool EruptionMarker::DoesShapeHit(Shape* _shape, Matrix34 _transform) { return false; }

bool EruptionMarker::DoesRayHit(const Vector3& _rayStart, const Vector3& _rayDir, float _rayLen, Vector3* _pos, Vector3* _norm)
{
  return false;
}
