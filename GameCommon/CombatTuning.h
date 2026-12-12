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

} // namespace Game
