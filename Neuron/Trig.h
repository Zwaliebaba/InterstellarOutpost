#pragma once

/* The number of units around a full circle (degrees) */
#define TRIG_DEGREES	360

/* conversion macros - convert to radians for std:: functions */
#define DEG_TO_RAD(x)	((x)*3.14159265358979323846/180.0)
#define RAD_TO_DEG(x)	((x)*180.0/3.14159265358979323846)

/* Initialize/Shutdown (no-ops, kept for compatibility) */
bool trigInitialize();
void trigShutDown();

/* 
 * Trig functions - input angle in degrees (0-360)
 * These call std::sin/std::cos with radians internally.
 * For new code, prefer using std::sin/std::cos directly with radians.
 */
FRACT trigSin(int32_t angle);
FRACT trigCos(int32_t angle);

/* Inverse trig - returns angle in degrees */
FRACT trigInvCos(FRACT val);
FRACT trigInvSin(FRACT val);
