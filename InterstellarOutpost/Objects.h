/*
 * Objects.h
 *
 * A header file that groups together all the object header files
 *
 */
#ifndef _objects_h
#define _objects_h

#include "Bullet.h"
#include "Droid.h"
#include "Feature.h"
#include "ObjectDef.h"
#include "ObjMem.h"
#include "Structure.h"

#include "AI.h"
#include "Function.h"
#include "Move.h"
#include "Stats.h"

/* Initialize the object system */
extern BOOL objInitialize(void);

/* Shutdown the object system */
extern BOOL objShutdown(void);

/*reverses the order of the list so the first entry becomes the last and the
last entry becomes the first!*/
template <typename T>
inline void reverseObjectList(ObjectList<T>& list) { list.reverse(); }

#endif
