/*
 * RayCast.h
 *
 * Raycaster functions
 */
#ifndef _raycast_h
#define _raycast_h

#define NUM_RAYS		360
#define RAY_ANGLE		((float)(2*PI/NUM_RAYS))
#define RAY_LENGTH		(TILE_UNITS * 5)

// maximum length for a visiblity ray
#define RAY_MAXLEN	0x7ffff

/* Initialize the visibility rays */
bool rayInitialize(void);

/* The raycast intersection callback.
 * Return FALSE if no more points are required, TRUE otherwise
 */
using RAY_CALLBACK = bool(*)(int32_t x, int32_t y, int32_t dist);

/* cast a ray from x,y (world coords) at angle ray (0-NUM_RAYS) */
void rayCast(uint32_t x, uint32_t y, uint32_t ray, uint32_t length, RAY_CALLBACK callback);

// Calculate the angle to cast a ray between two points
uint32_t rayPointsToAngle(int32_t x1, int32_t y1, int32_t x2, int32_t y2);

/* Distance of a point from a line.
 * NOTE: This is not 100% accurate - it approximates to get the square root
 *
 * This is based on Graphics Gems II setion 1.3
 */
int32_t rayPointDist(int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t px, int32_t py);

// Calculates the maximum height and distance found along a line from any
// point to the edge of the grid
void getBestPitchToEdgeOfGrid(uint32_t x, uint32_t y, uint32_t direction, int32_t* pitch);

void getPitchToHighestPoint(uint32_t x, uint32_t y, uint32_t direction, uint32_t thresholdDistance, int32_t* pitch);

#endif
