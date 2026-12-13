#include "pch.h"

#include "CombatTuning.h"
#include "FlightTuning.h"
#include "ShipFlight.h"
#include "ShipPrediction.h"
#include "StationField.h"

#include <algorithm>
#include <deque>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameAppTests
{

namespace
{

/// The server's flying of one ship, as FlightServer::Fly does it: the same ShipFlight and the same gun.
struct ReferenceShip
{
  Game::ShipFlight flight{Game::SHIP_START_WORLD, Game::SHIP_START_FACING};
  int laserCooldownTicks = 0;

  bool Fly(const Game::ShipCommand& _command, std::span<const Neuron::WorldRect> _obstaclesWorld)
  {
    flight.Step(_command.throttle, _command.turn, _obstaclesWorld);
    laserCooldownTicks = std::max(0, laserCooldownTicks - 1);
    if (!_command.fire || laserCooldownTicks > 0)
    {
      return false;
    }
    laserCooldownTicks = Game::LASER_COOLDOWN_TICKS;
    return true;
  }
};

/// A pilot's hands over a few seconds: speed up, turn both ways, slow down, with the trigger on and off.
Game::ShipCommand ScriptedCommand(std::uint32_t _tick)
{
  Game::ShipCommand command;
  command.sequence = _tick;
  command.throttle = _tick < 60 ? Game::ThrottleInput::Raise : (_tick > 200 ? Game::ThrottleInput::Lower : Game::ThrottleInput::Hold);
  command.turn = (_tick / 25) % 3 == 0 ? Game::TurnInput::Left : ((_tick / 25) % 3 == 1 ? Game::TurnInput::None : Game::TurnInput::Right);
  command.fire = (_tick / 40) % 2 == 0;
  return command;
}

Game::ShipFlightState StartState()
{
  Game::ShipFlightState state;
  state.positionWorld = Game::SHIP_START_WORLD;
  state.facing = Game::SHIP_START_FACING;
  return state;
}

} // namespace

TEST_CLASS(ShipPredictionTests)
{
public:
  TEST_METHOD(WithTheServersOwnCommandsThereIsNothingToCorrect)
  {
    // A station across the ship's path, so blocking is replayed too.
    const std::vector<Neuron::WorldRect> stations = {
      {Game::SHIP_START_WORLD.x - 3.0f, Game::SHIP_START_WORLD.y + 4.0f, Game::SHIP_START_WORLD.x + 3.0f, Game::SHIP_START_WORLD.y + 6.0f}};
    // The server lags the client by a few commands, as it does under delay, and the snapshot carries its state.
    for (const std::size_t lagTicks : {std::size_t{0}, std::size_t{1}, std::size_t{7}})
    {
      ReferenceShip server;
      Game::ShipPrediction prediction(StartState(), 0);
      std::deque<Game::ShipCommand> unapplied;
      for (std::uint32_t tick = 1; tick <= 300; ++tick)
      {
        const Game::ShipCommand command = ScriptedCommand(tick);
        const bool predictedFire = prediction.Step(command, stations);
        unapplied.push_back(command);
        if (unapplied.size() > lagTicks)
        {
          const bool serverFire = server.Fly(unapplied.front(), stations);
          unapplied.pop_front();
          if (lagTicks == 0)
          {
            Assert::AreEqual(serverFire, predictedFire);
          }
          const std::vector<Game::ShipCommand> replay(unapplied.begin(), unapplied.end());
          prediction.Reconcile(server.flight.State(), server.laserCooldownTicks, replay, stations);
          Assert::AreEqual(0.0f, prediction.CorrectionWorld().x);
          Assert::AreEqual(0.0f, prediction.CorrectionWorld().y);
        }
      }
    }
  }

  TEST_METHOD(TheGunFiresWhenReadyAndThenEveryCooldown)
  {
    Game::ShipPrediction prediction(StartState(), 0);
    Game::ShipCommand fire;
    fire.fire = true;
    std::vector<int> firedTicks;
    for (int tick = 1; tick <= 30; ++tick)
    {
      if (prediction.Step(fire, {}))
      {
        firedTicks.push_back(tick);
      }
    }
    Assert::IsTrue(firedTicks == std::vector<int>{1, 1 + Game::LASER_COOLDOWN_TICKS, 1 + 2 * Game::LASER_COOLDOWN_TICKS});
  }

  TEST_METHOD(ASmallCorrectionIsBlendedAwayWithoutAJump)
  {
    Game::ShipPrediction prediction(StartState(), 0);
    const Neuron::WorldVector drawnBefore = prediction.DrawnPositionWorld(1.0f);

    Game::ShipFlightState server = StartState();
    server.positionWorld.x += 0.5f;
    prediction.Reconcile(server, 0, {}, {});
    Assert::AreEqual(server.positionWorld.x, prediction.State().positionWorld.x);
    Assert::AreEqual(drawnBefore.x, prediction.DrawnPositionWorld(1.0f).x, 1e-6f);

    prediction.Blend(Game::PREDICTION_BLEND_MS / 2);
    Assert::AreEqual(drawnBefore.x + 0.25f, prediction.DrawnPositionWorld(1.0f).x, 1e-5f);
    prediction.Blend(Game::PREDICTION_BLEND_MS / 2);
    Assert::AreEqual(server.positionWorld.x, prediction.DrawnPositionWorld(1.0f).x);
  }

  TEST_METHOD(ALargeCorrectionSnaps)
  {
    Game::ShipPrediction prediction(StartState(), 0);
    Game::ShipFlightState server = StartState();
    server.positionWorld.y -= Game::PREDICTION_SNAP_TILES;
    prediction.Reconcile(server, 0, {}, {});
    Assert::AreEqual(server.positionWorld.y, prediction.DrawnPositionWorld(1.0f).y);
    Assert::AreEqual(0.0f, prediction.CorrectionWorld().y);
  }
};

} // namespace GameAppTests
