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
  int32_t index;
  char* pString;
};

// store array access data
struct ARRAY_INDEXES
{
  int32_t dimensions;
  int32_t elements[VAR_MAX_DIMENSIONS];
};

/* Set the current input buffer for the lexer */
void scrvSetInputBuffer(const char* pBuffer, uint32_t size);

void scrvGetErrorData(int* pLine, char** ppText);

/* A simple error reporting routine */
void scrv_error(const char* pMessage, ...);

// parse a value file
int scrv_parse(void);

// Lookup a type
bool scrvLookUpType(char* pIdent, INTERP_TYPE* pType);

// Lookup a variable identifier
bool scrvLookUpVar(char* pIdent, uint32_t* pIndex);

// Lookup an array identifier
bool scrvLookUpArray(char* pIdent, uint32_t* pIndex);

// Whether the script is run immediately or stored for later use
using SCRV_TYPE = enum _scrv_type
{
  SCRV_EXEC,
  SCRV_NOEXEC,
};

// Add a new context to the list
bool scrvAddContext(char* pID, SCRIPT_CONTEXT* psContext, SCRV_TYPE type);

// Get a context from the list
bool scrvGetContext(char* pID, SCRIPT_CONTEXT** ppsContext);

// Add a new base pointer variable
bool scrvAddBasePointer(struct INTERP_VAL* psVal);

// Check all the base pointers to see if they have died
void scrvUpdateBasePointers(void);

// remove a base pointer from the list
void scrvReleaseBasePointer(struct INTERP_VAL* psVal);

// create a group structure for a ST_GROUP variable
bool scrvNewGroup(struct INTERP_VAL* psVal);

// release a ST_GROUP variable
void scrvReleaseGroup(struct INTERP_VAL* psVal);

// Initialize the script value module
bool scrvInitialize(void);

// Shut down the script value module
void scrvShutDown(void);

// reset the script value module
void scrvReset(void);

// Load a script value file
bool scrvLoad(const char* pData, uint32_t size);

// Link any object types to the actual pointer values
//extern BOOL scrvLinkValues(void);

// Find a base object from it's id
bool scrvGetBaseObj(uint32_t id, BASE_OBJECT** ppsObj);

// Find a string from it's (string)id
bool scrvGetString(char* pStringID, char** ppString);
