#ifndef _ivi_
#define _ivi_

#include "piedef.h"

#ifdef iV_DDX
#endif

#define iV_DIVSHIFT			15

#define iV_RSHIFT	  	 		12
#define iV_RMULTP				(1L<<iV_RSHIFT)
#define iV_MSHIFT		 		10

#define  iV_POLY_MAX_POINTS	 pie_MAX_POLY_SIZE

#ifdef iV_DDX
#endif

/*
 *	Global Type Definitions
 */

// Basic type (replace with framework definitions)

extern void iV_Reset();
extern void iV_ShutDown(void);



#endif
