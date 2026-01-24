#pragma once

/* The number of units around a full circle (degrees) */
#define TRIG_DEGREES	360

/* conversion macros - convert to radians for std:: functions */
#define DEG_TO_RAD(x)	((x)*3.14159265358979323846/180.0)
#define RAD_TO_DEG(x)	((x)*180.0/3.14159265358979323846)

/* Initialize/Shutdown (no-ops, kept for compatibility) */
extern BOOL trigInitialize();
extern void trigShutDown();

/* 
 * Trig functions - input angle in degrees (0-360)
 * These call std::sin/std::cos with radians internally.
 * For new code, prefer using std::sin/std::cos directly with radians.
 */
extern FRACT trigSin(SDWORD angle);
extern FRACT trigCos(SDWORD angle);

/* Inverse trig - returns angle in degrees */
extern FRACT trigInvCos(FRACT val);
extern FRACT trigInvSin(FRACT val);
