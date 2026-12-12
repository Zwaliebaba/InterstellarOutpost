// Every number that tunes the combat slice: the snapshot, sensors, damage and the drones (Design/MVP-Combat.md). Tuning
// changes these, not the model.
#pragma once

namespace Game
{

/// How often a player is sent the world. MVP-Combat.md §2 starts this at 3, 20 snapshots a second; it stays at 1 until
/// the client draws other ships between snapshots and predicts its own (§5), so that until then nothing steps every
/// third tick.
inline constexpr int SNAPSHOT_INTERVAL_TICKS = 1;
inline constexpr int COMMAND_QUEUE_LIMIT = 4;          // about 65 ms of commands before the oldest are dropped
inline constexpr float SENSOR_RANGE_TILES = 24.0f;     // a ship this near any ship of the player's faction is sent
inline constexpr float SENSOR_HYSTERESIS_TILES = 4.0f; // and stays sent until this much further out

// Orders and the drones (MVP-Combat.md §4).
inline constexpr float ARRIVE_TILES = 0.5f;           // a MoveTo is done this near its point
inline constexpr float ATTACK_RANGE_TILES = 8.0f;     // inside the laser's 12 tiles, so most shots that leave the gun can land
inline constexpr float FOLLOW_TILES = 2.0f;           // how far behind its leader a following ship keeps
inline constexpr float STEER_SLACK_DEGREES = 4.0f;    // off the bearing by less than half a facing step and this, a ship
                                                      // far from its point flies on rather than flicking between facings
inline constexpr float STEER_SLACK_MIN_TILES = 4.0f;  // nearer than this it turns to the nearest facing every time
inline constexpr float DRONE_AGGRO_TILES = 10.0f;     // a drone attacks a player this near; about half a screen
inline constexpr float DRONE_LEASH_TILES = 16.0f;     // and gives up on one this far from its patrol route
inline constexpr int DRONE_LASER_COOLDOWN_TICKS = 24; // 2.5 shots a second, half the player's rate

} // namespace Game
