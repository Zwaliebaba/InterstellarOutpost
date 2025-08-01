#pragma once

typedef struct WEAPON
{
	UDWORD			nStat;				// The stats for the weapon type
	UDWORD			hitPoints;
	UDWORD			ammo;
	UDWORD			lastFired;			// When the weapon last fired
	UDWORD			recoilValue;
} WEAPON;


