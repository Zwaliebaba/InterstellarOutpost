// Every number that tunes the asteroid belt and the Miners (Design/MVP-Mining.md §3 and §4). Tuning changes these, not the model.
#pragma once

namespace Game
{

// The belt (§3). A straight band the rocks drift along, from its upstream end to its downstream end.
inline constexpr float BELT_DRIFT_TILES_PER_SECOND = 0.1f; // a tile every 10 s (Design.md, Asteroids): a rock crosses the belt in 4 minutes
inline constexpr float BELT_LENGTH_TILES = 24.0f;          // along the drift
inline constexpr float BELT_WIDTH_TILES = 6.0f;            // across it; every rock lies wholly inside
inline constexpr int BELT_START_ROCKS = 15;                // a fresh belt, spread along its length
inline constexpr int BELT_MAX_ROCKS = 20;                  // no rock enters while the belt holds this many
inline constexpr int BELT_REFILL_TICKS = 1200;             // 20 s between rocks entering; about 12 rocks are in the belt at rest
inline constexpr int BELT_PLACEMENT_TRIES = 8; // places tried across the width for a rock clear of the others, before the last is kept

// A rock's ore, and the size it is drawn and blocks at for what is left (§3).
inline constexpr int ROCK_ORE_LARGE = 300;                        // a Large rock enters this full
inline constexpr int ROCK_MEDIUM_BELOW_ORE = 200;                 // with less than this left a rock is Medium
inline constexpr int ROCK_SMALL_BELOW_ORE = 100;                  // and with less than this, Small; at none it is gone
inline constexpr int ROCK_ORE_MEDIUM = ROCK_MEDIUM_BELOW_ORE - 1; // a rock that enters Medium is as full as a Medium can be
inline constexpr int ROCK_ORE_SMALL = ROCK_SMALL_BELOW_ORE - 1;   // and one that enters Small, as full as a Small

// A rock's collision circle, by size: the half-width of its sprite's opaque pixels over 16 * sqrt(2) pixels a tile, the
// half-width of a world circle of one tile's radius on screen (ADR-023 has the measurement).
inline constexpr float ROCK_RADIUS_LARGE_TILES = 1.26f;  // Asteroid-Large is 57 px wide
inline constexpr float ROCK_RADIUS_MEDIUM_TILES = 0.86f; // Asteroid-Medium is 39 px wide
inline constexpr float ROCK_RADIUS_SMALL_TILES = 0.40f;  // Asteroid-Small is 18 px wide

// The Miners (§4): here so the belt and its ships are tuned in one place.
inline constexpr int MINERS_PER_PLAYER = 2; // each player owns this many, made with their profile (§0, 4)
inline constexpr float MINER_HULL = 60.0f;
inline constexpr float MINER_SHIELD = 20.0f;
inline constexpr int MINER_CAPACITY = 100;        // ore a Miner's hold carries before it hauls it home
inline constexpr float MINING_RANGE_TILES = 1.5f; // a Miner cuts from this near the rock
inline constexpr int MINING_ORE_PER_SECOND = 10;  // so a full hold takes 10 s of cutting
inline constexpr int MINER_RESPAWN_TICKS = 900;   // 15 s from a Miner's destruction to its return, docked, with its order
inline constexpr float STALL_TILES = 0.5f;        // a Miner that has moved less than this
inline constexpr int STALL_TICKS = 180;           // in this long, on its way, gives up on its rock for the next-nearest

} // namespace Game
