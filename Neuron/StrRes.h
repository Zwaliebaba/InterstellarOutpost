/*
 * StrRes.h
 *
 * String resource interface functions
 *
 */
#ifndef _strres_h
#define _strres_h
#include "Treap.h"

/* A string block */
using STR_BLOCK = struct _str_block
{
  char** apStrings;
  UDWORD idStart, idEnd;

#ifdef _DEBUG
  UDWORD* aUsage;
#endif

  struct _str_block* psNext;
};

/* An ID entry */
using STR_ID = struct _str_id
{
  UDWORD id;
  char* pIDStr;
};

/* A String Resource */
using STR_RES = struct _str_res
{
  TREAP* psIDTreap;		// The treap to store string identifiers
  STR_BLOCK* psStrings;		// The store for the strings themselves
  UDWORD init, ext;		// Sizes for the string blocks
  UDWORD nextID;			// The next free ID
};

/* Create a string resource object */
extern BOOL strresCreate(STR_RES** ppsRes, UDWORD init, UDWORD ext);

/* Release a string resource object */
extern void strresDestroy(STR_RES* psRes);

/* Release the id strings, but not the strings themselves,
 * (they can be accessed only by id number).
 */
extern void strresReleaseIDStrings(STR_RES* psRes);

/* Load a list of string ID's from a memory buffer
 * id == 0 should be a default string which is returned if the
 * requested string is not found.
 */
extern BOOL strresLoadFixedID(STR_RES* psRes, STR_ID* psID, UDWORD numID);

/* Return the ID number for an ID string */
extern BOOL strresGetIDNum(STR_RES* psRes, const char* pIDStr, UDWORD* pIDNum);

/* Return the stored ID string that matches the string passed in */
extern BOOL strresGetIDString(STR_RES* psRes, char* pIDStr, char** ppStoredID);

/* Get the string from an ID number */
extern char* strresGetString(STR_RES* psRes, UDWORD id);

/* Load a string resource file */
extern BOOL strresLoad(STR_RES* psRes, const char* pData, UDWORD size);

/* Return the the length of a STRING */
extern UDWORD stringLen(const char * pStr);

/* Copy a STRING */
extern void stringCpy(char * pDest, const char * pSrc);

/* Get the ID number for a string*/
extern UDWORD strresGetIDfromString(const STR_RES * psRes, const char * pString);

#endif
