#pragma once

#include "Event.h"
#include "Interp.h"
#include "Parse.h"

/* Whether to include debug info when compiling */
enum SCR_DEBUGTYPE
{
  SCR_DEBUGINFO,		// Generate debug info
  SCR_NODEBUG,		// Do not generate debug info
};

#define SCRIPTTYPE SCR_DEBUGINFO

// Initialize the script library
bool scriptInitialize(EVENT_INIT* psInit);

// Shutdown the script library
void scriptShutDown(void);

/***********************************************************************************
 *
 * Compiler setup functions
 */

/* Set the type table */
void scriptSetTypeTab(TYPE_SYMBOL* psTypeTab);

/* Set the function table */
void scriptSetFuncTab(FUNC_SYMBOL* psFuncTab);

/* Set the external variable table */
void scriptSetExternalTab(VAR_SYMBOL* psExtTab);

/* Set the object variable table */
void scriptSetObjectTab(VAR_SYMBOL* psObjTab);

/* Set the constant table */
void scriptSetConstTab(CONST_SYMBOL* psConstTab);

/* Set the callback table */
void scriptSetCallbackTab(CALLBACK_SYMBOL* psCallTab);

/* Set the type equivalence table */
void scriptSetTypeEquiv(TYPE_EQUIV* psTypeTab);

/***********************************************************************************
 *
 * Compiler functions
 */

/* Compile a script program */
bool scriptCompile(const char* pData, uint32_t fileSize, SCRIPT_CODE** ppsProg, SCR_DEBUGTYPE debugType);

/* Free a SCRIPT_CODE structure */
void scriptFreeCode(SCRIPT_CODE* psCode);

/* Display the contents of a program in readable form */
void cpPrintProgram(SCRIPT_CODE* psProg);

/* Lookup a script variable */
bool scriptGetVarIndex(SCRIPT_CODE* psCode, char* pID, uint32_t* pIndex);

/* Run a compiled script */
bool interpRunScript(SCRIPT_CONTEXT* psContext, INTERP_RUNTYPE runType, uint32_t index, uint32_t offset);

/***********************************************************************************
 *
 * Event system functions
 */

// Whether a context is released when there are no active triggers for it
enum CONTEXT_RELEASE
{
  CR_RELEASE,		// release the context
  CR_NORELEASE,	// do not release the context
};

// reset the event system
void eventReset(void);

// Initialize the create/release function array - specify the maximum value type
bool eventInitValueFuncs(int32_t maxType);

// a create function for data stored in an INTERP_VAL
using VAL_CREATE_FUNC = bool(*)(INTERP_VAL* psVal);

// a release function for data stored in an INTERP_VAL
using VAL_RELEASE_FUNC = void(*)(INTERP_VAL* psVal);

// Add a new value create function
bool eventAddValueCreate(INTERP_TYPE type, VAL_CREATE_FUNC create);

// Add a new value release function
bool eventAddValueRelease(INTERP_TYPE type, VAL_RELEASE_FUNC release);

// Create a new context for a script
bool eventNewContext(SCRIPT_CODE* psCode, CONTEXT_RELEASE release, SCRIPT_CONTEXT** ppsContext);

// Copy a context, including variable values
bool eventCopyContext(SCRIPT_CONTEXT* psContext, SCRIPT_CONTEXT** ppsNew);

// Add a new object to the trigger system
// Time is the application time at which all the triggers are to be started
bool eventRunContext(SCRIPT_CONTEXT* psContext, uint32_t time);

// Remove a context from the event system
void eventRemoveContext(SCRIPT_CONTEXT* psContext);

// Set a global variable value for a context
bool eventSetContextVar(SCRIPT_CONTEXT* psContext, uint32_t index, INTERP_TYPE type, uint32_t data);

// Get the value pointer for a variable index
bool eventGetContextVal(SCRIPT_CONTEXT* psContext, uint32_t index, INTERP_VAL** ppsVal);

// Process all the currently active triggers
// Time is the application time at which all the triggers are to be processed
void eventProcessTriggers(uint32_t currTime);

// Activate a callback trigger
void eventFireCallbackTrigger(TRIGGER_TYPE callback);

/***********************************************************************************
 *
 * Support functions for writing instinct functions
 */

/* Pop a number of values off the stack checking their types
 * This is used by instinct functions to get their parameters
 * The varargs part is a set of INTERP_TYPE, UDWORD * pairs.
 * The value of the parameter is stored in the DWORD pointed to by the UDWORD *
 */
bool stackPopParams(int32_t numParams, ...);

/* Push a value onto the stack without using a value structure */
bool stackPushResult(INTERP_TYPE type, int32_t data);

/***********************************************************************************
 *
 * Script library instinct functions
 *
 * These would be declared in the function symbol array:
 *
 *	{ "traceOn",				interpTraceOn,			VAL_VOID,
 *		0, { VAL_VOID } },
 *	{ "traceOff",				interpTraceOff,			VAL_VOID,
 *		0, { VAL_VOID } },
 *	{ "setEventTrigger",		eventSetTrigger,		VAL_VOID,
 *		2, { VAL_EVENT, VAL_TRIGGER } },
 *	{ "eventTraceLevel",		eventSetTraceLevel,		VAL_VOID,
 *		1, { VAL_INT } },
 *
 */

/* Instinct function to turn on tracing */
bool interpTraceOn(void);

/* Instinct function to turn off tracing */
bool interpTraceOff(void);

// Change the trigger assigned to an event
// This is an instinct function that takes a VAL_EVENT and VAL_TRIGGER as parameters
bool eventSetTrigger(void);

// set the event tracing level
//   0 - no tracing
//   1 - only fired triggers
//   2 - added and fired triggers
//   3 - as 2 but show tested but not fired triggers as well
bool eventSetTraceLevel(void);

