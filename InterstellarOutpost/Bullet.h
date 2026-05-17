/*
 * Bullet.h
 *
 * Structure definitions for bullets.  A "bullet" is created whenever a
 * weapon is fired, and stores the visual effects and delayed damage etc of
 * a weapon.
 *
 */
#ifndef _bullet_h
#define _bullet_h

#include "ObjectDef.h"

/* The active bullets */
inline PROJ_OBJECT* psActiveBullets;

//used for passing data to the checkBurnDamage function
struct FIRE_BOX
{
  int16_t x1, y1;
  int16_t x2, y2;
  int16_t rad;
};

/* Initilise the bullet system */
bool bulletInitialize(void);

/* Shut Down the bullet system */
void bulletShutdown(void);

/* Return an empty bullet structure */
bool getBullet(PROJ_OBJECT** ppsBullet);

/* Release a bullet structure for later reuse */
void releaseBullet(PROJ_OBJECT* psBullet);

/* Release all the bullets in the game */
void freeAllBullets(void);

/* Update the current bullet */
void updateBullet(PROJ_OBJECT* psBullet);

/*Apply the damage to an object due to fire range*/
void checkBurnDamage(BASE_OBJECT* apsList, PROJ_OBJECT* psBullet, FIRE_BOX* pFireBox);

#endif
