#pragma once

/* The number of units around a full circle */
#define TRIG_DEGREES	360

/* conversion macros */
#define DEG_TO_RAD(x)	(x*PI/180.0)
#define RAD_TO_DEG(x)	(x*180.0/PI)

/* Initialize the Trig tables */
extern BOOL trigInitialize();

/* Shutdown the trig tables */
extern void trigShutDown();

/* Lookup trig functions: CAREFULL, THEY ARE ON DEGREES, NOT RAD like std::cos and std::sin */
extern FRACT trigSin(SDWORD angle);
extern FRACT trigCos(SDWORD angle);
extern FRACT trigInvSin(FRACT val);
extern FRACT trigInvCos(FRACT val);
