#pragma once

/* Maximum number of TEXT items in any one Yacc rule */
#define TEXT_BUFFERS 10

/* Definition for the chunks of code that are used within the compiler */
struct CODE_BLOCK
{
  uint32_t size;		// size of the code block
  uint32_t* pCode;		// pointer to the code data
  uint32_t debugEntries;
  SCRIPT_DEBUG* psDebug;	// Debugging info for the script.
  INTERP_TYPE type;		// The type of the code block
};

/* The chunk of code returned from parsing a parameter list. */
struct PARAM_BLOCK
{
  uint32_t numParams;
  INTERP_TYPE* aParams;	// List of parameter types
  uint32_t size;
  uint32_t* pCode;		// The code that puts the parameters onto the stack
};

/* The types of a functions parameters, returned from parsing a parameter declaration */
struct PARAM_DECL
{
  uint32_t numParams;
  INTERP_TYPE* aParams;
};

/* The chunk of code used while parsing a conditional statement */
struct COND_BLOCK
{
  uint32_t numOffsets;
  uint32_t* aOffsets;	// Positions in the code that have to be
  // replaced with the offset to the end of the
  // conditional statment (for the jumps).
  uint32_t size;
  uint32_t* pCode;
  uint32_t debugEntries;	// Number of debugging entries in psDebug.
  SCRIPT_DEBUG* psDebug;		// Debugging info for the script.
};

/* The possible access types for a type */
using ACCESS_TYPE = enum _access_type
{
  AT_SIMPLE,			// The type represents a simple data value
  AT_OBJECT,			// The type represents an object
};

// function pointer for script variable saving
// if pBuffer is NULL the script system is just asking how much space the saved variable will require
// otherwise pBuffer points to an array to store the value in
using SCR_VAL_SAVE = bool(*)(INTERP_TYPE type, uint32_t data, uint8_t* pBuffer, uint32_t* pSize);
// function pointer for script variable loading
using SCR_VAL_LOAD = bool(*)(int32_t version, INTERP_TYPE type, uint8_t* pBuffer, uint32_t size, uint32_t* pData);

/* Type for a user type symbol */
struct TYPE_SYMBOL
{
  int16_t typeID;		// The type id to use in the type field of values
  int16_t accessType;	// Whether the type is an object or a simple value
  const char* pIdent;	// Type identifier
  SCR_VAL_SAVE saveFunc;	// load and save functions
  SCR_VAL_LOAD loadFunc;	// 
};

/* Type for a variable identifier declaration */
struct VAR_IDENT_DECL
{
  char* pIdent;						// variable identifier
  int32_t dimensions;						// number of dimensions of an array - 0 for normal var
  int32_t elements[VAR_MAX_DIMENSIONS];	// number of elements in an array 
};

/* Type for a variable symbol */
struct VAR_SYMBOL
{
  const char* pIdent;	// variable's identifier
  INTERP_TYPE type;		// variable type
  STORAGE_TYPE storage;	// Where the variable is stored
  INTERP_TYPE objType;	// The object type if this is an object variable
  uint32_t index;		// Index of the variable in its data space
  SCRIPT_VARFUNC get, set;	// Access functions if the variable is stored in an object/in-game
  int32_t dimensions;						// number of dimensions of an array - 0 for normal var
  int32_t elements[VAR_MAX_DIMENSIONS];	// number of elements in an array 

  VAR_SYMBOL* psNext;
};

/* Type for an array access block */
struct ARRAY_BLOCK
{
  VAR_SYMBOL* psArrayVar;
  int32_t dimensions;

  uint32_t size;
  uint32_t* pCode;
  uint32_t debugEntries;	// Number of debugging entries in psDebug.
  SCRIPT_DEBUG* psDebug;		// Debugging info for the script.
};

/* Type for a constant symbol */
struct CONST_SYMBOL
{
  const char* pIdent;	// variable's identifier
  INTERP_TYPE type;		// variable type

  /* The actual value of the constant. 
	 * Only one of these will be valid depending on type.
	 * A union is not used as a union cannot be statically initialised
	 */
  bool bval;
  int32_t ival;
  void* oval;
  //	float			fval;
};

/* The chunk of code used to reference an object variable */
struct OBJVAR_BLOCK
{
  VAR_SYMBOL* psObjVar;	// The object variables symbol

  uint32_t size;
  uint32_t* pCode;		// The code to get the object value on the stack
};

/* The maximum number of parameters for an instinct function */
#define INST_MAXPARAMS		20

/* Type for a function symbol */
struct FUNC_SYMBOL
{
#ifndef NOSCRIPT
  const char* pIdent;	// function's identifier
#endif
  SCRIPT_FUNC pFunc;		// Pointer to the instinct function
#ifndef NOSCRIPT
  INTERP_TYPE type;		// function type
  uint32_t numParams;	// Number of parameters to the function
  INTERP_TYPE aParams[INST_MAXPARAMS];
  // List of parameter types
  bool script;		// Whether the function is defined in the script
  // or a C instinct function
  uint32_t size;		// The size of script code
  uint32_t* pCode;		// The code for a function if it is defined in the script
  uint32_t location;	// The position of the function in the final code block
  uint32_t debugEntries;	// Number of debugging entries in psDebug.
  SCRIPT_DEBUG* psDebug;		// Debugging info for the script.

  struct FUNC_SYMBOL* psNext;
#endif
};

/* The type for a variable declaration */
struct VAR_DECL
{
  INTERP_TYPE type;
  STORAGE_TYPE storage;
};

/* The type for a trigger sub declaration */
struct TRIGGER_DECL
{
  TRIGGER_TYPE type;
  uint32_t size;
  uint32_t* pCode;
  uint32_t time;
};

/* Type for a trigger symbol */
struct TRIGGER_SYMBOL
{
  char* pIdent;	// Trigger's identifier
  uint32_t index;		// The triggers index number
  TRIGGER_TYPE type;		// Trigger type
  uint32_t size;		// Code size for the trigger
  uint32_t* pCode;		// The trigger code
  uint32_t time;		// How often to check the trigger

  uint32_t debugEntries;
  SCRIPT_DEBUG* psDebug;

  struct TRIGGER_SYMBOL* psNext;
};

/* The type for a callback trigger symbol */
struct CALLBACK_SYMBOL
{
  const char* pIdent;	// Callback identifier
  TRIGGER_TYPE type;		// user defined callback id >= TR_CALLBACKSTART
  SCRIPT_FUNC pFunc;		// Pointer to the instinct function
  uint32_t numParams;	// Number of parameters to the function
  INTERP_TYPE aParams[INST_MAXPARAMS];
  // List of parameter types
};

/* Type for an event symbol */
struct EVENT_SYMBOL
{
  char* pIdent;	// Event's identifier
  uint32_t index;		// the events index number
  uint32_t size;		// Code size for the event
  uint32_t* pCode;		// Event code
  int32_t trigger;	// Index of the event's trigger

  uint32_t debugEntries;
  SCRIPT_DEBUG* psDebug;

  struct EVENT_SYMBOL* psNext;
};

/* The table of user types */
extern TYPE_SYMBOL* asScrTypeTab;

/* The table of external variables and their access functions */
extern VAR_SYMBOL* asScrExternalTab;

/* The table of object variable access routines */
extern VAR_SYMBOL* asScrObjectVarTab;

/* The table of instinct function type definitions */
extern FUNC_SYMBOL* asScrInstinctTab;

/* The table of constant variables */
extern CONST_SYMBOL* asScrConstantTab;

/* The table of callback triggers */
extern CALLBACK_SYMBOL* asScrCallbackTab;

/* Set the current input buffer for the lexer */
void scriptSetInputBuffer(const char* pBuffer, uint32_t size);

/* Set off the scenario file parser */
#ifdef __cplusplus
extern "C" int scr_parse(void);
#else
int scr_parse(void);
#endif

/* Give an error message */
void scr_error(const char* pMessage, ...);

void scriptGetErrorData(int* pLine, char** ppText);

/* Look up a type symbol */
bool scriptLookUpType(char* pIdent, INTERP_TYPE* pType);

/* Add a new variable symbol */
bool scriptAddVariable(VAR_DECL* psStorage, VAR_IDENT_DECL* psVarIdent);

/* Add a new trigger symbol */
bool scriptAddTrigger(const char* pIdent, TRIGGER_DECL* psDecl, uint32_t line);

/* Add a new event symbol */
bool scriptDeclareEvent(char* pIdent, EVENT_SYMBOL** ppsEvent);

// Add the code to a defined event
bool scriptDefineEvent(EVENT_SYMBOL* psEvent, CODE_BLOCK* psCode, int32_t trigger);

/* Look up a variable symbol */
bool scriptLookUpVariable(char* pIdent, VAR_SYMBOL** ppsSym);

/* Look up a constant variable symbol */
bool scriptLookUpConstant(char* pIdent, CONST_SYMBOL** ppsSym);

/* Lookup a trigger symbol */
bool scriptLookUpTrigger(char* pIdent, TRIGGER_SYMBOL** ppsTrigger);

/* Lookup a callback trigger symbol */
bool scriptLookUpCallback(char* pIdent, CALLBACK_SYMBOL** ppsCallback);

/* Lookup an event symbol */
bool scriptLookUpEvent(char* pIdent, EVENT_SYMBOL** ppsEvent);

// return type

// parameter types

// The code block

/* Look up a function symbol */
bool scriptLookUpFunction(char* pIdent, FUNC_SYMBOL** ppsSym);

