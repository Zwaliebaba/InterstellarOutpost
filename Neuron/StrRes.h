/*
 * StrRes.h
 *
 * String resource interface functions
 *
 * String resources are loaded from flat JSON objects that map a string
 * identifier to its text, e.g. { "MISC_CLOSE": "Close" }. This replaced the
 * original lex/yacc ".txt" parser. The WRF resource files that list which
 * string files to load are still parsed by LexYacc/Resource.l / Resource.y.
 */
#ifndef _strres_h
#define _strres_h

#include "types.h"

#include <deque>
#include <string>
#include <unordered_map>

/* An ID entry - used to register the fixed string identifiers (see Text.cpp) */
using STR_ID = struct _str_id
{
  UDWORD id;
  char* pIDStr;
};

/* A String Resource.
 *
 * idToIndex maps an identifier ("MISC_CLOSE") to its numeric id, and strings
 * holds the text for each id. id 0 is the default string, returned when a
 * lookup fails. A deque keeps element addresses stable as further strings are
 * loaded, so pointers handed out by strresGetString remain valid.
 */
struct STR_RES
{
  std::unordered_map<std::string, UDWORD> idToIndex;
  std::deque<std::string> strings;
  UDWORD nextID;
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

/* Load a string resource file (a flat JSON object of id -> text) */
extern BOOL strresLoad(STR_RES* psRes, const char* pData, UDWORD size);

/* Return the the length of a STRING */
extern UDWORD stringLen(const char * pStr);

/* Copy a STRING */
extern void stringCpy(char * pDest, const char * pSrc);

/* Get the ID number for a string*/
extern UDWORD strresGetIDfromString(const STR_RES * psRes, const char * pString);

#endif
