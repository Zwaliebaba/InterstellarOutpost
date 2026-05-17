/*
 * Projectile types and function headers
 *
 * Gareth Jones 11/7/97
 */

#ifndef _PROJECTILE_H_
#define _PROJECTILE_H_

#include "anim.h"
#include "base.h"
#include "BulletDef.h"
#include "movedef.h"
#include "statsdef.h"
#include "Weapons.h"

// the last unit that did damage - used by script functions
extern BASE_OBJECT* g_pProjLastAttacker;
extern uint32_t selectedPlayer;

// whether an object is in a fire
#define IN_FIRE		0x01
// whether an object has just left the fire, but is still burning
#define BURNING		0x02

// how long an object burns for after leaving a fire
#define BURN_TIME	10000
// how much damaga a second an object takes when it is burning
#define BURN_DAMAGE	15

bool proj_InitSystem(void);
void proj_UpdateAll(void);
bool proj_Shutdown(void);

PROJ_OBJECT* proj_GetFirst(void);
PROJ_OBJECT* proj_GetNext(void);

void proj_FreeAllProjectiles(void);
bool proj_SendProjectile(WEAPON* psWeap, BASE_OBJECT* psAttacker, int32_t player, uint32_t tarX, uint32_t tarY, uint32_t tarZ, BASE_OBJECT* psTarget,
                         bool bVisible);

// return whether a weapon is direct or indirect
bool proj_Direct(WEAPON_STATS* psStats);

// return the maximum range for a weapon
int32_t proj_GetLongRange(WEAPON_STATS* psStats, int32_t dz);

/*
// The fattest macro around - change this little bastard at your peril
#define GFX_VISIBLE(psObj)	(							\
	(													\
		(psObj->player == selectedPlayer)				\
	)													\
	||													\
	(													\
		(psObj->psSource != NULL)						\
		&&												\
		(												\
			(psObj->psSource->type == OBJ_STRUCTURE && psObj->psSource->player == selectedPlayer) ||\
			(psObj->psSource->type == OBJ_STRUCTURE && psObj->psSource->visible[selectedPlayer]) ||\
			(psObj->psSource->type == OBJ_DROID     && psObj->psSource->visible[selectedPlayer]) ||\
			(psObj->psSource->type == OBJ_DROID     && psObj->psSource->player == selectedPlayer) \
		)												\
	)													\
	||													\
	(													\
		(psObj->psDest != NULL)							\
		&&												\
		(												\
			(psObj->psDest->type == OBJ_STRUCTURE && psObj->psDest->player == selectedPlayer) ||\
			(psObj->psDest->type == OBJ_STRUCTURE && psObj->psSource->visible[selectedPlayer]) ||\
			(psObj->psDest->type == OBJ_DROID     && psObj->psDest->visible[selectedPlayer]) ||\
			(psObj->psDest->type == OBJ_DROID     && psObj->psSource->player == selectedPlayer) \
		)												\
	)													\
	||													\
	(													\
		godMode											\
	)													\
)														
*/
uint32_t calcDamage(uint32_t baseDamage, WEAPON_EFFECT weaponEffect, BASE_OBJECT* psTarget);
bool gfxVisible(PROJ_OBJECT* psObj);

bool justBeenHitByEW(BASE_OBJECT* psObj);
void objectShimmy(BASE_OBJECT* psObj);


#endif	/* _PROJECTILE_H_ */
