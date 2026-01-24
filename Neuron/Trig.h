#pragma once

/* The number of units around a full circle */
#define TRIG_DEGREES	360

/* conversion macros */
#define DEG_TO_RAD(x)	((x)*3.14159265358979323846/180.0)
#define RAD_TO_DEG(x)	((x)*180.0/3.14159265358979323846)

/* Trig functions - input angle in degrees (0-360) */
extern FRACT trigSin(SDWORD angle);
extern FRACT trigCos(SDWORD angle);

/* Inverse cosine - returns angle in degrees */
extern FRACT trigInvCos(FRACT val);
