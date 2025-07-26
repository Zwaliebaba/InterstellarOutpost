#include "pch.h"
#include "debug_render.h"
#include "math_utils.h"
#include "matrix34.h"
#include "preferences.h"
#include "profiler.h"
#include "random_number.h"
#include "resource.h"
#include "shape.h"

#include "soundsystem.h"

#include "app.h"
#include "camera.h"
#include "entity_grid.h"
#include "explosion.h"
#include "gametimer.h"
#include "landscape.h"
#include "location.h"
#include "particle_system.h"
#include "renderer.h"
#include "team.h"
#include "unit.h"

#include "armyant.h"
#include "anthill.h"
#include "darwinian.h"

ArmyAnt::ArmyAnt()
  : Entity(),
    m_orders(NoOrders),
    m_targetFound(false),
    m_spiritId(-1) { m_type = TypeArmyAnt; }

void ArmyAnt::Begin()
{
  Entity::Begin();

  SetShape();

  m_onGround = true;

  m_scale = 1.0 + syncsfrand(0.9);

  m_wayPoint = m_pos;
  m_wayPoint.y = g_app->m_location->m_landscape.m_heightMap->GetValue(m_wayPoint.x, m_wayPoint.z);

  float speed = m_stats[StatSpeed];
  speed *= (1.0 + syncsfrand(0.4));
  if (speed < 0)
    speed = 0;
  if (speed > 255)
    speed = 255;
  m_stats[StatSpeed] = static_cast<unsigned char>(speed);
}

void ArmyAnt::SetShape()
{
  for (int i = 0; i < 3; ++i)
  {
    char shapeName[256];
    if (i == 0)
      strcpy(shapeName, "armyant.shp");
    else
      sprintf(shapeName, "armyant%d.shp", i + 1);

    char filename[256];
    Team* team = g_app->m_location->m_teams[m_id.GetTeamId()];
    int colourId = team->m_lobbyTeam->m_colourId;
    int groupId = team->m_lobbyTeam->m_coopGroupPosition;
    sprintf(filename, "%s_%d_%d", shapeName, colourId, groupId);

    m_shapes[i] = g_app->m_resource->GetShape(filename, false);
    if (!m_shapes[i])
    {
      m_shapes[i] = g_app->m_resource->GetShapeCopy(shapeName, false, false);
      ConvertShapeColoursToTeam(m_shapes[i], m_id.GetTeamId(), false);
      g_app->m_resource->AddShape(m_shapes[i], filename);
    }
  }
  m_shape = m_shapes[0];

  constexpr char carryMarkerName[] = "MarkerCarry";
  m_carryMarker = m_shape->m_rootFragment->LookupMarker("MarkerCarry");
  ASSERT_TEXT(m_carryMarker, "ArmyAnt: Can't get Marker(%s) from shape(%s), probably a corrupted file\n", carryMarkerName,
              m_shape->m_name);
}

bool ArmyAnt::ChangeHealth(int _amount, int _damageType)
{
  bool dead = m_dead;

  Entity::ChangeHealth(_amount);

  if (m_dead && !dead)
  {
    //
    // We just died

    Matrix34 transform(m_front, g_upVector, m_pos);
    transform.f *= m_scale;
    transform.u *= m_scale;
    transform.r *= m_scale;
    g_explosionManager.AddExplosion(m_shape, transform);

    //
    // Drop any spirits we are carrying

    if (m_spiritId != -1)
    {
      if (g_app->m_location->m_spirits.ValidIndex(m_spiritId))
      {
        Spirit* spirit = g_app->m_location->m_spirits.GetPointer(m_spiritId);
        if (spirit && spirit->m_state == Spirit::StateAttached)
        {
          spirit->CollectorDrops();
          spirit->m_vel = m_vel;
        }
      }
      m_spiritId = -1;
    }
  }

  return true;
}

bool ArmyAnt::Advance(Unit* _unit)
{
  bool amIDead = Entity::Advance(_unit);

  if (!m_onGround)
    AdvanceInAir(_unit);

  if (!amIDead && !m_dead && m_onGround)
  {
    switch (m_orders)
    {
      case NoOrders:
        OrderReturnToBase();
        break;
      case ScoutArea:
        amIDead = AdvanceScoutArea();
        break;
      case CollectSpirit:
        amIDead = AdvanceCollectSpirit();
        break;
      case CollectEntity:
        amIDead = AdvanceCollectEntity();
        break;
      case AttackEnemy:
        amIDead = AdvanceAttackEnemy();
        break;
      case ReturnToBase:
        amIDead = AdvanceReturnToBase();
        break;
      case BaseDestroyed:
        amIDead = AdvanceBaseDestroyed();
        break;
    }

    if (!m_targetFound)
      m_targetFound = SearchForTargets();

    //
    // Keep attached spirits attached to us

    if (g_app->m_location->m_spirits.ValidIndex(m_spiritId))
    {
      Spirit* spirit = g_app->m_location->m_spirits.GetPointer(m_spiritId);
      if (spirit && spirit->m_state == Spirit::StateAttached)
      {
        Vector3 carryPos, carryVel;
        GetCarryMarker(carryPos, carryVel);
        spirit->m_pos = carryPos;
        spirit->m_vel = carryVel;
      }
    }
  }

  //
  // Move the legs on our model

  int currentIndex = -1;
  for (int i = 0; i < 3; ++i)
  {
    if (m_shape == m_shapes[i])
    {
      currentIndex = i;
      break;
    }
  }

  int newIndex = -1;
  while (true)
  {
    newIndex = syncrand() % 3;
    if (newIndex != currentIndex)
      break;
  }

  m_shape = m_shapes[newIndex];

  return amIDead;
}

bool ArmyAnt::AdvanceScoutArea()
{
  bool arrived = AdvanceToTargetPosition();
  if (arrived)
  {
    Entity* targetEntity = g_app->m_location->GetEntity(m_targetId);
    if (targetEntity)
    {
      if (targetEntity->m_type == TypeDarwinian)
        m_orders = CollectEntity;
      else
        m_orders = AttackEnemy;
    }
    else
      OrderReturnToBase();
  }
  return false;
}

bool ArmyAnt::AdvanceCollectSpirit()
{
  Spirit* s = nullptr;
  if (g_app->m_location->m_spirits.ValidIndex(m_spiritId))
    s = g_app->m_location->m_spirits.GetPointer(m_spiritId);

  if (!s || s->m_state == Spirit::StateDeath || s->m_state == Spirit::StateAttached || s->m_state == Spirit::StateInEgg)
  {
    m_spiritId = -1;
    m_targetFound = false;
    OrderReturnToBase();
    return false;
  }

  m_wayPoint = s->m_pos;
  m_wayPoint.y = g_app->m_location->m_landscape.m_heightMap->GetValue(m_wayPoint.x, m_wayPoint.z);
  bool arrived = AdvanceToTargetPosition();
  if (arrived)
  {
    s->CollectorArrives();
    OrderReturnToBase();
  }

  return false;
}

bool ArmyAnt::AdvanceCollectEntity()
{
  //
  // Is our entity still here

  Entity* targetEntity = g_app->m_location->GetEntity(m_targetId);
  if (!targetEntity || targetEntity->m_dead)
  {
    m_targetId.SetInvalid();
    m_targetFound = false;
    OrderReturnToBase();
    return false;
  }

  //
  // Make sure he is still capturable

  auto targetDarwinian = static_cast<Darwinian*>(targetEntity);
  if (targetDarwinian->m_state == Darwinian::StateCapturedByAnt)
  {
    m_targetId.SetInvalid();
    m_targetFound = false;
    OrderReturnToBase();
    return false;
  }

  //
  // Go after him

  m_wayPoint = targetEntity->m_pos;
  bool arrived = AdvanceToTargetPosition();
  if (arrived)
  {
    targetDarwinian->AntCapture(m_id);
    OrderReturnToBase();
  }

  return false;
}

bool ArmyAnt::AdvanceAttackEnemy()
{
  //
  // Is our entity still here

  Entity* targetEntity = g_app->m_location->GetEntity(m_targetId);
  if (!targetEntity || targetEntity->m_dead)
  {
    m_targetId.SetInvalid();
    m_targetFound = false;
    OrderReturnToBase();
    return false;
  }

  //
  // Go after him

  m_wayPoint = targetEntity->m_pos;

  if (targetEntity->m_type == TypeEngineer)
    m_wayPoint.y = g_app->m_location->m_landscape.m_heightMap->GetValue(m_wayPoint.x, m_wayPoint.z);

  bool arrived = AdvanceToTargetPosition();
  if (arrived)
  {
    targetEntity->ChangeHealth(-1);
    for (int i = 0; i < 3; ++i)
    {
      auto vel = Vector3(SFRAND(15.0f), 15.0, SFRAND(15.0f));
      vel.y += syncfrand(15.0f);
      g_app->m_particleSystem->CreateParticle(m_pos, vel, Particle::TypeMuzzleFlash);
    }
    g_app->m_soundSystem->TriggerEntityEvent(this, "Attack");
  }

  return false;
}

bool ArmyAnt::AdvanceReturnToBase()
{
  bool arrived = AdvanceToTargetPosition();
  if (arrived)
  {
    Building* building = g_app->m_location->GetBuilding(m_buildingId);

    if (!building)
    {
      // Our anthill has been destroyed
      bool newBaseFound = SearchForAntHill();
      if (!newBaseFound)
        m_orders = BaseDestroyed;
      return false;
    }
    if (building && building->m_type == Building::TypeAntHill)
    {
      auto antHill = static_cast<AntHill*>(building);
      antHill->m_numAntsInside++;

      // Drop off any spirits we are carrying
      if (g_app->m_location->m_spirits.ValidIndex(m_spiritId))
      {
        Spirit* spirit = g_app->m_location->m_spirits.GetPointer(m_spiritId);
        if (spirit && spirit->m_state == Spirit::StateAttached)
        {
          antHill->m_numSpiritsInside++;
          g_app->m_location->m_spirits.RemoveData(m_spiritId);
        }
      }

      // Any Darwinians being carried are now killed
      Entity* entity = g_app->m_location->GetEntity(m_targetId);
      if (entity && entity->m_type == TypeDarwinian)
      {
        auto darwinian = static_cast<Darwinian*>(entity);
        if (darwinian->m_state == Darwinian::StateCapturedByAnt)
          darwinian->ChangeHealth(darwinian->m_stats[StatHealth] * -2);
      }
    }

    return true;
  }

  return false;
}

bool ArmyAnt::AdvanceBaseDestroyed()
{
  bool arrived = AdvanceToTargetPosition();
  if (arrived)
    SearchForRandomPosition();

  return false;
}

void ArmyAnt::OrderReturnToBase()
{
  Building* building = g_app->m_location->GetBuilding(m_buildingId);
  if (building)
  {
    m_wayPoint = building->m_pos;
    m_wayPoint.y = g_app->m_location->m_landscape.m_heightMap->GetValue(m_wayPoint.x, m_wayPoint.z);
    m_orders = ReturnToBase;
  }
  else
  {
    bool newBaseFound = SearchForAntHill();
    if (!newBaseFound)
    {
      m_buildingId = -1;
      m_orders = BaseDestroyed;
    }
  }
}

bool ArmyAnt::SearchForTargets()
{
  bool targetFound = false;

  if (!targetFound)
    targetFound = SearchForSpirits();
  if (!targetFound)
    targetFound = SearchForEnemies();

  return targetFound;
}

bool ArmyAnt::SearchForSpirits()
{
  Spirit* found = nullptr;
  int spiritId = -1;
  float closest = 999999.9;

  for (int i = 0; i < g_app->m_location->m_spirits.Size(); ++i)
  {
    if (g_app->m_location->m_spirits.ValidIndex(i))
    {
      Spirit* s = g_app->m_location->m_spirits.GetPointer(i);
      float theDist = (s->m_pos - m_pos).Mag();

      if (theDist <= ARMYANT_SEARCHRANGE && theDist < closest && (s->m_state == Spirit::StateBirth || s->m_state ==
        Spirit::StateFloating))
      {
        found = s;
        spiritId = i;
        closest = theDist;
      }
    }
  }

  if (found)
  {
    m_spiritId = spiritId;
    m_orders = CollectSpirit;
    return true;
  }

  return false;
}

bool ArmyAnt::SearchForEnemies()
{
  WorldObjectId enemyId = g_app->m_location->m_entityGrid->GetBestEnemy(m_pos.x, m_pos.z, 0.0, ARMYANT_SEARCHRANGE,
                                                                        m_id.GetTeamId());
  Entity* enemy = g_app->m_location->GetEntity(enemyId);

  if (enemy && !enemy->m_dead && enemy->m_type != TypeDarwinian && enemy->m_type != TypeHarvester)
  {
    m_targetId = enemyId;
    m_orders = AttackEnemy;
    return true;
  }

  return false;
}

bool ArmyAnt::SearchForAntHill()
{
  int buildingId = -1;
  float nearest = 500.0;

  for (int i = 0; i < g_app->m_location->m_buildings.Size(); ++i)
  {
    if (g_app->m_location->m_buildings.ValidIndex(i))
    {
      Building* building = g_app->m_location->m_buildings[i];

      if (building->m_type == Building::TypeAntHill && g_app->m_location->IsFriend(building->m_id.GetTeamId(), m_id.GetTeamId()))
      {
        float distance = (building->m_pos - m_pos).Mag();
        if (distance < nearest)
        {
          buildingId = building->m_id.GetUniqueId();
          nearest = distance;
        }
      }
    }
  }

  if (buildingId != -1)
  {
    m_buildingId = buildingId;
    OrderReturnToBase();
    return true;
  }

  return false;
}

bool ArmyAnt::SearchForRandomPosition()
{
  float distToSpawnPoint = (m_pos - m_spawnPoint).Mag();
  float chanceOfReturn = (distToSpawnPoint / 400.0f);
  if (chanceOfReturn >= 1.0 || syncfrand(1.0f) <= chanceOfReturn)
  {
    // We have strayed too far from our spawn point
    // So head back there now
    Vector3 returnVector = m_spawnPoint - m_pos;
    returnVector.SetLength(100.0f);
    m_wayPoint = m_pos + returnVector;
  }
  else
  {
    float distance = 100.0;
    float angle = syncsfrand(2.0 * M_PI);

    m_wayPoint = m_pos + Vector3(sin(angle) * distance, 0.0, cos(angle) * distance);
    m_wayPoint = PushFromObstructions(m_wayPoint);
  }

  m_wayPoint.y = g_app->m_location->m_landscape.m_heightMap->GetValue(m_wayPoint.x, m_wayPoint.z);
  return true;
}

bool ArmyAnt::AdvanceToTargetPosition()
{
  //
  // Work out where we want to be next

  float speed = m_stats[StatSpeed];
  Vector3 oldPos = m_pos;

  if (m_orders == CollectEntity || m_orders == AttackEnemy)
    speed *= 2.0;

  Vector3 actualDir = (m_wayPoint - m_pos).Normalise();
  Vector3 newPos = m_pos + actualDir * speed * SERVER_ADVANCE_PERIOD;
  //newPos = PushFromObstructions( newPos );
  newPos.y = g_app->m_location->m_landscape.m_heightMap->GetValue(newPos.x, newPos.z);
  Vector3 moved = newPos - oldPos;
  if (moved.Mag() > speed * SERVER_ADVANCE_PERIOD)
    moved.SetLength(speed * SERVER_ADVANCE_PERIOD);
  newPos = m_pos + moved;

  m_pos = newPos;
  m_vel = (m_pos - oldPos) / SERVER_ADVANCE_PERIOD;
  m_front = (newPos - oldPos).Normalise();
  m_front.RotateAroundY(syncsfrand(0.2));

  float distance = (m_pos - m_wayPoint).Mag();
  if (distance < m_vel.Mag() * SERVER_ADVANCE_PERIOD || distance < 1.0)
  {
    m_vel.Zero();
    return true;
  }

  return false;
}

void ArmyAnt::GetCarryMarker(Vector3& _pos, Vector3& _vel)
{
  Vector3 groundUp = g_app->m_location->m_landscape.m_normalMap->GetValue(m_pos.x, m_pos.z);
  Matrix34 mat(m_front, groundUp, m_pos);
  _pos = m_carryMarker->GetWorldMatrix(mat).pos;
  _vel = m_vel;
}

void ArmyAnt::Render(float _predictionTime)
{
  if (m_dead)
    return;

  Vector3 predictedPos = m_pos + m_vel * _predictionTime;
  Vector3 predictedUp = g_upVector;

  g_app->m_renderer->SetObjectLighting();
  glDisable(GL_TEXTURE_2D);

  Matrix34 mat(m_front, predictedUp, predictedPos);
  mat.u *= m_scale;
  mat.f *= m_scale;
  mat.r *= m_scale;

  m_shape->Render(_predictionTime, mat);

  g_app->m_renderer->UnsetObjectLighting();
}
