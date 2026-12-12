// Every number that tunes flight and the camera (Design/MVP-Flight.md §4 and §6). Tuning changes these, not the model.
#pragma once

#include <cstdint>

namespace Game
{

inline constexpr int TICKS_PER_SECOND = 60;
inline constexpr float TICK_SECONDS = 1.0f / static_cast<float>(TICKS_PER_SECOND);
inline constexpr float TICK_MS = 1000.0f / static_cast<float>(TICKS_PER_SECOND);

inline constexpr float TURN_STEP_MS = 45.0f;                // one 22.5-degree step; the first step is immediate
inline constexpr float THRUST_TILES_PER_SECOND_SQ = 6.0f;   // about 0.7 s to full speed
inline constexpr float MAX_SPEED_TILES_PER_SECOND = 4.0f;   // E/W about 90 px/s
inline constexpr float DRAG_PER_SECOND = 1.5f;              // coasts from full speed to rest in about 3 s
inline constexpr float REST_SPEED_TILES_PER_SECOND = 0.05f; // below this, drag stops the ship outright
inline constexpr float SHIP_HALF_EXTENT_TILES = 0.4f;       // the Frigate's collision square is 0.8 x 0.8 tiles

inline constexpr float LOOKAHEAD_SECONDS = 0.5f;           // the camera leads by this much of the velocity
inline constexpr float LOOKAHEAD_SMOOTHING_SECONDS = 0.4f; // and settles on it in about this long

inline constexpr int FIELD_SIZE_TILES = 48; // the soft wall runs round [0, 48) x [0, 48)

} // namespace Game
