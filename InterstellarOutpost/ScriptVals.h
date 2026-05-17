#pragma once

#include "base.h"
#include "Event.h"
#include "Interp.h"

// The possible types of initialisation values
using INIT_TYPE = enum _init_type
{
  IT_BOOL,
  IT_INDEX,
  IT_STRING,
};

// All the possible values that may be used to initialise a variable
struct VAR_INIT
{
  INIT_TYPE type;
  SDWORD index;
  char* pString;
};

// store array access data
struct ARRAY_INDEXES
{
  SDWORD dimensions;
  SDWORD elements[VAR_MAX_DIMENSIONS];
};

/* Set the current input buffer for the lexer */
void scrvSetInputBuffer(const char* pBuffer, UDWORD size);

void scrvGetErrorData(int* pLine, char** ppText);

/* A simple error reporting routine */
void scrv_error(const char* pMessage, ...);

// parse a value file
int scrv_parse(void);

// Lookup a type
BOOL scrvLookUpType(char* pIdent, INTERP_TYPE* pType);

// Lookup a variable identifier
BOOL scrvLookUpVar(char* pIdent, UDWORD* pIndex);

// Lookup an array identifier
BOOL scrvLookUpArray(char* pIdent, UDWORD* pIndex);

// Whether the script is run immediately or stored for later use
using SCRV_TYPE = enum _scrv_type
{
  SCRV_EXEC,
  SCRV_NOEXEC,
};

// Add a new context to the list
BOOL scrvAddContext(char* pID, SCRIPT_CONTEXT* psContext, SCRV_TYPE type);

// Get a context from the list
BOOL scrvGetContext(char* pID, SCRIPT_CONTEXT** ppsContext);

// Add a new base pointer variable
BOOL scrvAddBasePointer(struct INTERP_VAL* psVal);

// Check all the base pointers to see if they have died
void scrvUpdateBasePointers(void);

// remove a base pointer from the list
void scrvReleaseBasePointer(struct INTERP_VAL* psVal);

// create a group structure for a ST_GROUP variable
BOOL scrvNewGroup(struct INTERP_VAL* psVal);

// release a ST_GROUP variable
void scrvReleaseGroup(struct INTERP_VAL* psVal);

// Initialize the script value module
BOOL scrvInitialize(void);

// Shut down the script value module
void scrvShutDown(void);

// reset the script value module
void scrvReset(void);

// Load a script value file
BOOL scrvLoad(const char* pData, UDWORD size);

// Link any object types to the actual pointer values
//extern BOOL scrvLinkValues(void);

// Find a base object from it's id
BOOL scrvGetBaseObj(UDWORD id, BASE_OBJECT** ppsObj);

// Find a string from it's (string)id
BOOL scrvGetString(char* pStringID, char** ppString);
