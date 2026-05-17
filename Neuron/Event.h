#pragma once

#include "Interp.h"

/* The number of values in a context value chunk */
#define CONTEXT_VALS 20

/* One chunk of variables for a script context */
struct VAL_CHUNK
{
  INTERP_VAL asVals[CONTEXT_VALS];

  struct VAL_CHUNK* psNext;
};

/* The number of links in a context event link chunk */
#define CONTEXT_LINKS	10

/* One chunk of event links for a script context */
struct LINK_CHUNK
{

    struct _link_chunk* psNext;
};

/* The data needed within an object to run a script */
struct SCRIPT_CONTEXT
{
  SCRIPT_CODE* psCode;		// The actual script to run
  VAL_CHUNK* psGlobals;		// The objects copy of the global variables
  int32_t triggerCount;	// Number of currently active triggers
  enum CONTEXT_RELEASE release;		// Whether to release the context when there are no triggers
  int16_t id;

  struct SCRIPT_CONTEXT* psNext;
};

// The Event initialisation data
struct EVENT_INIT
{
  uint16_t valInit, valExt;	// value chunk init values
  uint16_t trigInit, trigExt;	// trigger chunk init values
  uint16_t contInit, contExt;	// context chunk init values
};

/*
 * A currently active trigger.
 * If the type of the triggger == TR_PAUSE, the trigger number stored is the
 * index of the trigger to replace this one when the event restarts
 */
struct ACTIVE_TRIGGER
{
  uint32_t testTime;
  SCRIPT_CONTEXT* psContext;
  int16_t type;			// enum - TRIGGER_TYPE
  int16_t trigger;
  uint16_t event;
  uint16_t offset;

  struct ACTIVE_TRIGGER* psNext;
};

// The list of currently active triggers
extern ACTIVE_TRIGGER* psTrigList;

// The list of callback triggers
extern ACTIVE_TRIGGER* psCallbackList;

// The currently allocated contexts
extern SCRIPT_CONTEXT* psContList;

/* Initialize the event system */
bool eventInitialize(EVENT_INIT* psInit);

// Shutdown the event system
void eventShutDown(void);

// add a TR_PAUSE trigger to the event system.
bool eventAddPauseTrigger(SCRIPT_CONTEXT* psContext, uint32_t event, uint32_t offset, uint32_t time);

// Load a trigger into the system from a save game
bool eventLoadTrigger(uint32_t time, SCRIPT_CONTEXT* psContext, int32_t type, int32_t trigger, uint32_t event, uint32_t offset);

//resets the event timer - updateTime
void eventTimeReset(uint32_t initTime);
