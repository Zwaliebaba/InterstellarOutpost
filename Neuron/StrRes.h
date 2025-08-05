#pragma once

#include "Treap.h"

/* A string block */
typedef struct STR_BLOCK
{
  STRING** apStrings;
  UDWORD idStart, idEnd;

#ifdef _DEBUG
  UDWORD* aUsage;
#endif

  struct STR_BLOCK* psNext;
} STR_BLOCK;

/* An ID entry */
typedef struct _str_id
{
  UDWORD id;
  STRING* pIDStr;
} STR_ID;

/* A String Resource */
typedef struct STR_RES
{
  TREAP* psIDTreap;		// The treap to store string identifiers
  STR_BLOCK* psStrings;		// The store for the strings themselves
  UDWORD init, ext;		// Sizes for the string blocks
  UDWORD nextID;			// The next free ID
} STR_RES;

/* Create a string resource object */
extern BOOL strresCreate(STR_RES** ppsRes, UDWORD init, UDWORD ext);

/* Release a string resource object */
extern void strresDestroy(STR_RES* psRes);

/* Release the id strings, but not the strings themselves,
 * (they can be accessed only by id number).
 */
extern void strresReleaseIDStrings(const STR_RES* psRes);

/* Load a list of string ID's from a memory buffer
 * id == 0 should be a default string which is returned if the
 * requested string is not found.
 */
extern BOOL strresLoadFixedID(STR_RES* psRes, STR_ID* psID, UDWORD numID);

/* Return the ID number for an ID string */
extern BOOL strresGetIDNum(const STR_RES* psRes, STRING* pIDStr, UDWORD* pIDNum);

/* Return the stored ID string that matches the string passed in */
extern BOOL strresGetIDString(const STR_RES* psRes, STRING* pIDStr, STRING** ppStoredID);

/* Get the string from an ID number */
extern STRING* strresGetString(const STR_RES* psRes, UDWORD id);

/* Load a string resource file */
extern BOOL strresLoad(STR_RES* psRes, UBYTE* pData, UDWORD size);

/* Return the the length of a STRING */
extern UDWORD stringLen(const STRING* pStr);

/* Copy a STRING */
extern void stringCpy(STRING* pDest, const STRING* pSrc);

/* Get the ID number for a string*/
extern UDWORD strresGetIDfromString(const STR_RES* psRes, const STRING* pString);
