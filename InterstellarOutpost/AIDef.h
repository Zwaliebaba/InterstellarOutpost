#pragma once

#include "BaseObj.h"

typedef enum _ai_state
{
  AI_PAUSE,			// do no ai
  AI_ATTACK,			// attacking a target
  AI_MOVETOTARGET,	// moving to a target
  AI_MOVETOLOC,		// moving to a location
  AI_MOVETOSTRUCT,	// moving to a structure to build
  AI_BUILD,			// build a Structure
} AI_STATE;

typedef struct _ai_data
{
  AI_STATE state;
  BASE_OBJECT* psTarget;
} AI_DATA;
