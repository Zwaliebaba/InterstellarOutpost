#include "pch.h"
#include "target.h"
#include <gtime.h>
#include "base.h"
#include "Transform.h"
#include "ObjectDef.h"
#include "pieBlitFunc.h"
#include "ivispatch.h"
#include "vid.h"

extern uint32_t selectedPlayer;

#define TARGET_RESOURCES		// Allow targeting of resources.
#define TARGET_WALLS			// Allow targeting of walls.

#define MAX_TARGETS	32

struct TARGET
{
  uint16_t Type;
  BASE_OBJECT* psObj;
};

static bool FoundCurrent;
static uint16_t NumTargets;
static uint16_t TargetCurrent;
static uint32_t TargetCurrentID;
static TARGET TargetList[MAX_TARGETS];
static uint32_t TargetEndTime;
static BASE_OBJECT* TargetingObject;
static uint16_t TargetingType;

extern uint32_t currentGameFrame;

// Initialize the targeting system.
//
void targetInitialize(void)
{
  TargetCurrent = 0;
  TargetCurrentID = UINT32_MAX;
}

// Reset the target list, call once per frame.
//
void targetOpenList(BASE_OBJECT* psTargeting)
{
  NumTargets = 0;
  FoundCurrent = false;
  TargetingObject = psTargeting;
}

void targetCloseList(void)
{
  if (!FoundCurrent)
  {
    //		targetAquireNew();
  }
  //DBPRINTF(("%d %d %d\n",NumTargets,TargetCurrent,TargetCurrentID);
}

//// Aquire a new target.
////
//BASE_OBJECT *targetAquireNew(void)
//{
//	BASE_OBJECT *psObj;
//
//	// First try and target the nearest threat.
//	if( (psObj=targetAquireNearestObj(TargetingObject,TARGET_TYPE_THREAT)) != NULL) {
//		DBPRINTF(("Targeting threat\n"));
//		return psObj;
//	}
//
//	// if that failed then attempt to target the nearest object.
//	if( (psObj=targetAquireNearestObj(TargetingObject,TARGET_TYPE_ANY)) != NULL) {
//		DBPRINTF(("Targeting any\n"));
//		return psObj;
//	}
//
//	TargetCurrent = 0;
//	TargetCurrentID = UDWORD_MAX;
//
//	return NULL;
//}

/*
	DROID_WEAPON,		// Weapon droid
	DROID_SENSOR,		// Sensor droid
	DROID_ECM,			// ECM droid
	DROID_CONSTRUCT,	// Constructor droid
	DROID_PERSON,		// person
	DROID_CYBORG,		// cyborg-type thang
	DROID_TRANSPORTER,	// guess what this is!
	DROID_COMMAND,		// Command droid
	DROID_REPAIR,		// Repair droid
	DROID_DEFAULT,		// Default droid
	DROID_ANY,			// Any droid, Only used as a parameter for intGotoNextDroidType(droidtype).
*/

// Tell the targeting system what type of droid is doing the targeting.
//
void targetSetTargetable(uint16_t DroidType) { TargetingType = DroidType; }

void targetAdd(BASE_OBJECT* psObj)
{
  UNUSEDPARAMETER(psObj);
}

// Call whenever an object is removed. probably don't need this as
// the list is rebuilt every frame any way.
//
void targetKilledObject(BASE_OBJECT* psObj)
{
  UNUSEDPARAMETER(psObj);
}

//// Aquire the target nearest to the specified screen coords.
////
//BASE_OBJECT *targetAquireNearestScreen(SWORD x,SWORD y,UWORD TargetType)
//{
//	UWORD i;
//	UWORD Nearesti = 0;
//	UDWORD NearestDsq = UDWORD_MAX;
//	UDWORD dx,dy;
//	UDWORD Dsq;
//	BASE_OBJECT *NearestObj = NULL;
//	BASE_OBJECT *psObj;
//
//	for(i=0; i<NumTargets; i++) {
//		psObj = TargetList[i].psObj;
//		dx = fabs(psObj->sDisplay.screenX - x);
//		dy = fabs(psObj->sDisplay.screenY - y);
//		Dsq = dx*dx+dy*dy;
//		if(Dsq < NearestDsq) {
//			if(TargetList[i].Type & TargetType) {
//				NearestDsq = Dsq;
//				Nearesti = i;
//				NearestObj = psObj;
//			}
//		}
//	}
//
//	if(NearestObj != NULL) {
//		TargetCurrent = Nearesti;
//		if(TargetCurrentID != NearestObj->id) {
//			TargetCurrentID = NearestObj->id;
//			targetStartAnim();
//		}
//	}
//
//	return NearestObj;
//}

// Aquire the target nearest the vector from x,y to the top of the screen.
//
BASE_OBJECT* targetAquireNearestView(int16_t x, int16_t y, uint16_t TargetType)
{
  uint16_t i;
  uint16_t Nearesti = 0;
  //	UDWORD NearestDsq = UDWORD_MAX;
  uint32_t NearestDx = UINT32_MAX;
  uint32_t dx, dy;
  //	UDWORD Dsq;
  BASE_OBJECT* NearestObj = nullptr;
  BASE_OBJECT* psObj;

  for (i = 0; i < NumTargets; i++)
  {
    psObj = TargetList[i].psObj;
    dx = fabs(psObj->sDisplay.screenX - x);
    dy = fabs(psObj->sDisplay.screenY - y);
    //		Dsq = dx*dx+dy*dy*4;
    dx += dy / 2;
    if (dx < NearestDx)
      if (TargetList[i].Type & TargetType)
      {
        NearestDx = dx;
        Nearesti = i;
        NearestObj = psObj;
      }

    //		if(Dsq < NearestDsq) {
    //			if(TargetList[i].Type & TargetType) {
    //				NearestDsq = Dsq;
    //				Nearesti = i;
    //				NearestObj = psObj;
    //			}
    //		}
  }

  if (NearestObj != nullptr)
  {
    TargetCurrent = Nearesti;
    if (TargetCurrentID != NearestObj->id)
    {
      //printf("set1 %d\n",TargetCurrentID);
      TargetCurrentID = NearestObj->id;
      targetStartAnim();
    }
  }
  else
    TargetCurrentID = UINT32_MAX;

  return NearestObj;
}

//// Aquire the target nearest to the specified object.
////
//BASE_OBJECT *targetAquireNearestObj(BASE_OBJECT *psObj,UWORD TargetType)
//{
//	if(psObj != NULL) {
//		return targetAquireNearestScreen(psObj->sDisplay.screenX,psObj->sDisplay.screenY,TargetType);
//	} else {
//		return NULL;
//	}
//}

// Aquire the target nearest to the specified object.
//
BASE_OBJECT* targetAquireNearestObjView(BASE_OBJECT* psObj, uint16_t TargetType)
{
  if (psObj != nullptr)
    return targetAquireNearestView(static_cast<int16_t>(psObj->sDisplay.screenX), static_cast<int16_t>(psObj->sDisplay.screenY), TargetType);
  return nullptr;
}

//// Aquire the next target in the target list.
////
//BASE_OBJECT *targetAquireNext(UWORD TargetType)
//{
//	BASE_OBJECT *Target = NULL;
//
//	if(NumTargets) {
//		UWORD OldCurrent = TargetCurrent;
//
//		TargetCurrent++;
//
//		while( (Target == NULL) && (TargetCurrent < NumTargets) ) {
//			// Target is of required type?
//			if(TargetList[TargetCurrent].Type & TargetType) {
//				Target = TargetList[TargetCurrent].psObj;
//			}
//
//			TargetCurrent++;
//		}
//
//
//		if(Target == NULL) {
//			TargetCurrent = 0;
//
//			while( (Target == NULL) && (TargetCurrent < OldCurrent) ) {
//				// Target is of required type?
//				if(TargetList[TargetCurrent].Type & TargetType) {
//					Target = TargetList[TargetCurrent].psObj;
//				}
//
//				TargetCurrent++;
//			}
//		}
//
//		if(TargetCurrent >= NumTargets) {
//			TargetCurrent = 0;
//		}
//	}
//
//	if(Target != NULL) {
//		if(TargetCurrentID != Target->id) {
//			TargetCurrentID = Target->id;
//			targetStartAnim();
//		}
//	}
//
//	return Target;
//}

// Get the currently targeted object.
//
BASE_OBJECT* targetGetCurrent(void)
{
  if (TargetCurrentID != UINT32_MAX)
    return TargetList[TargetCurrent].psObj;

  return nullptr;
}

// Start the box zoom animation.
//
void targetStartAnim(void) { TargetEndTime = gameTime + GAME_TICKS_PER_SEC / 2; }

// Display a marker over the current target.
//
void targetMarkCurrent(void)
{
  int16_t x, y;
  int16_t Offset;
  int16_t x0, y0, x1, y1;

  //printf("%d\n",TargetCurrentID);
  if (TargetCurrentID == UINT32_MAX)
    return;

  x = static_cast<int16_t>(TargetList[TargetCurrent].psObj->sDisplay.screenX);
  y = static_cast<int16_t>(TargetList[TargetCurrent].psObj->sDisplay.screenY);

  // Make it zoom in.
  if (TargetEndTime > gameTime)
    Offset = static_cast<int16_t>(16 + (TargetEndTime - gameTime) / 2);
  else
    Offset = 16;


  x0 = static_cast<int16_t>(x - Offset);
  y0 = static_cast<int16_t>(y - Offset);
  x1 = static_cast<int16_t>(x + Offset);
  y1 = static_cast<int16_t>(y + Offset);

  iV_Line(x0, y0, x0 + 8, y0,Color::YELLOW);
  iV_Line(x0, y0, x0, y0 + 8,Color::YELLOW);

  iV_Line(x1, y0, x1 - 8, y0,Color::YELLOW);
  iV_Line(x1, y0, x1, y0 + 8,Color::YELLOW);

  iV_Line(x1, y1, x1 - 8, y1,Color::YELLOW);
  iV_Line(x1, y1, x1, y1 - 8,Color::YELLOW);

  iV_Line(x0, y1, x0 + 8, y1,Color::YELLOW);
  iV_Line(x0, y1, x0, y1 - 8,Color::YELLOW);
}
