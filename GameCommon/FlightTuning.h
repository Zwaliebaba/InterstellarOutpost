// Every number that tunes flight, the laser and the camera (Design/MVP-Flight.md §4, §4a and §6). Tuning changes these,
// not the model.
#pragma once

#include <cstdint>

namespace Game
{

inline constexpr int TICKS_PER_SECOND = 60;
inline constexpr float TICK_SECONDS = 1.0f / static_cast<float>(TICKS_PER_SECOND);
inline constexpr float TICK_MS = 1000.0f / static_cast<float>(TICKS_PER_SECOND);

inline constexpr float TURN_STEP_MS = TICK_MS;             // one 5.625-degree step a tick; the first step is immediate
inline constexpr float THRUST_TILES_PER_SECOND_SQ = 6.0f;  // W: about 0.7 s from a stop to full speed
inline constexpr float BRAKE_TILES_PER_SECOND_SQ = 8.0f;   // S: 0.5 s from full speed to a stop
inline constexpr float MAX_SPEED_TILES_PER_SECOND = 4.0f;  // E/W about 90 px/s
inline constexpr float SHIP_HALF_EXTENT_TILES = 0.4f;      // the Frigate's collision square is 0.8 x 0.8 tiles
inline constexpr float DESTROYER_HALF_EXTENT_TILES = 0.5f; // its hull art is about 1.25 times the Frigate's (ADR-015)

inline constexpr int LASER_COOLDOWN_TICKS = 12;              // five shots a second with Space held
inline constexpr float LASER_SPEED_TILES_PER_SECOND = 16.0f; // four times the ship's top speed
inline constexpr int LASER_LIFETIME_TICKS = 45;              // 0.75 s: a range of 12 tiles
inline constexpr float LASER_MUZZLE_TILES = 1.0f;            // a shot starts this far ahead of the ship, at the art's Gun point
inline constexpr float LASER_HIT_STANDOFF_TILES = 0.1f;      // a hit is reported this far short of the face it struck

inline constexpr float LOOKAHEAD_SECONDS = 0.5f;           // the camera leads by this much of the velocity
inline constexpr float LOOKAHEAD_SMOOTHING_SECONDS = 0.4f; // and settles on it in about this long

inline constexpr int FIELD_SIZE_TILES = 48; // the stations stand in [0, 48) x [0, 48); space goes on past it

} // namespace Game
