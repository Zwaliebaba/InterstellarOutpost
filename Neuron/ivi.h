//*************************************************************************
//***	ivi.h iVi engine definitions. [Sam Kerbeck]
//*	24-04-96.30-07-96 PC
//*	18-11-96.04-12-96	WIN'95
//*

#ifndef _ivi_
#define _ivi_

#include "piedef.h"

#ifdef iV_DDX
#endif

#define iV_DIVSHIFT			15
#define iV_DIVMULTP			(1<<iV_DIVSHIFT)

extern void iV_Error(long n, char* msge, ...);

//*************************************************************************

/*
 *	Global Macros
 */

//* Macros:
//*

#define iV_RSHIFT	  	 		12
#define iV_RMULTP				(1L<<iV_RSHIFT)
#define iV_MSHIFT		 		10

#define  iV_POLY_MAX_POINTS	 pie_MAX_POLY_SIZE

#ifdef iV_DDX
#endif

/*
 *	Global Type Definitions
 */

//*************************************************************************

#ifdef _WIN32
extern iError _iVERROR;
#endif

//*************************************************************************

#ifdef PSX
extern void iV_Initialize(void);
#endif
extern void iV_Reset(int bResetPal);
extern void iV_ShutDown(void);

//*************************************************************************

#endif
