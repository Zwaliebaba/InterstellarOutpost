/*
 * oPrint.h
 *
 * Object information printing routines
 *
 */
#ifndef _oprint_h
#define _oprint_h

// print out information about a base object
void printBaseObjInfo(BASE_OBJECT* psObj);

// print out information about a general component
void printComponentInfo(COMP_BASE_STATS* psStats);

// print out weapon information
void printWeaponInfo(WEAPON_STATS* psStats);

// print out information about a droid and it's components
void printDroidInfo(DROID* psDroid);

#endif
