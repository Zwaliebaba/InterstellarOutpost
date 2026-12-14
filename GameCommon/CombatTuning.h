// Every number that tunes the combat slice: the snapshot, sensors, damage and the drones (Design/MVP-Combat.md). Tuning
// changes these, not the model.
#pragma once

namespace Game
{

/// How often a player is sent their sector: 20 snapshots a second against the 60 Hz tick (MVP-Combat.md §2). The client
/// predicts its own ship between them and draws everything else on a delayed timeline (§5).
inline constexpr int SNAPSHOT_INTERVAL_TICKS = 3;
inline constexpr int COMMAND_QUEUE_LIMIT = 4;          // about 65 ms of commands before the oldest are dropped
inline constexpr float SENSOR_RANGE_TILES = 24.0f;     // a ship this near any ship of the player's faction is sent
inline constexpr float SENSOR_HYSTERESIS_TILES = 4.0f; // and stays sent until this much further out

// The client's timelines (MVP-Combat.md §5).
inline constexpr int INTERPOLATION_DELAY_MS = 100;   // other ships are drawn this far behind the newest snapshot: two intervals
inline constexpr float PREDICTION_SNAP_TILES = 1.0f; // a correction of the own ship this large or larger snaps
inline constexpr int PREDICTION_BLEND_MS = 100;      // and a smaller one is blended away over this long
// The furthest back the server rewinds the ships a shot is tested against, to where its shooter's client drew them (ADR-033):
// 500 ms: F8's 200 ms setting puts a ship about 500 ms behind the server (200 out, 200 back and the 100 ms draw delay above), and
// that is rewound fully. A client that claims more is held to this.
inline constexpr int REWIND_MAX_TICKS = 30;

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

// The safe zone round the Starbase (MVP-Network.md §4).
inline constexpr float SAFE_ZONE_TILES = 12.0f; // a station's footprint grown by this much: inside it nobody damages or is damaged

// Damage (MVP-Combat.md §3). Hull and shield are points; what a snapshot carries is their percentage.
inline constexpr float FRIGATE_HULL = 100.0f;
inline constexpr float FRIGATE_SHIELD = 40.0f; // four laser hits
inline constexpr float DRONE_HULL = 60.0f;     // six hits: a drone is a target, not a duel
inline constexpr float DRONE_SHIELD = 0.0f;
inline constexpr float LASER_DAMAGE = 10.0f;                    // Frigate against Frigate: 14 hits, about 2.8 s of steady fire
inline constexpr int SHIELD_RECHARGE_DELAY_TICKS = 180;         // 3 s out of harm before the shield comes back
inline constexpr float SHIELD_RECHARGE_PER_SECOND = 20.0f;      // a Frigate's, empty to full in 2 s
inline constexpr int DAMAGE_LIGHT_PERCENT = 66;                 // hull at or below this shows light damage
inline constexpr int DAMAGE_HEAVY_PERCENT = 33;                 // and at or below this, heavy
inline constexpr int RESPAWN_TICKS = 180;                       // 3 s from a player's destruction to their return
inline constexpr int DRONE_RESPAWN_TICKS = 600;                 // 10 s for a drone
inline constexpr float RAM_DAMAGE_PER_TILE_PER_SECOND = 6.0f;   // head-on at full speed, closing at 8 tiles/s: 48 each
inline constexpr float RAM_MIN_CLOSING_TILES_PER_SECOND = 1.0f; // slower than this a collision only stops the ships

} // namespace Game
