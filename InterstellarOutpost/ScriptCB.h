#pragma once

#include "DroidDef.h"
#include "StructureDef.h"

// The pointer to the droid that was just built for a CALL_NEWDROID
extern DROID* psScrCBDroidTaken;
extern DROID* psScrCBNewDroid;
extern STRUCTURE* psScrCBNewDroidFact;

// deal with unit takover(2)
bool scrCBDroidTaken(void);

// Deal with a CALL_NEWDROID
bool scrCBNewDroid(void);

// the attacker and target for a CALL_ATTACKED
extern BASE_OBJECT* psScrCBAttacker,* psScrCBTarget;

// Deal with a CALL_STRUCT_ATTACKED
bool scrCBStructAttacked(void);

// Deal with a CALL_DROID_ATTACKED
bool scrCBDroidAttacked(void);

// Deal with a CALL_ATTACKED
bool scrCBAttacked(void);

// deal with CALL_BUTTON_PRESSED
bool scrCBButtonPressed(void);

// the Droid that was selected for a CALL_DROID_SELECTED
extern DROID* psCBSelectedDroid;

// deal with CALL_DROID_SELECTED
bool scrCBDroidSelected(void);

// the object that was last killed for a CALL_OBJ_DESTROYED
extern BASE_OBJECT* psCBObjDestroyed;

// deal with a CALL_OBJ_DESTROYED
bool scrCBObjDestroyed(void);

// deal with a CALL_STRUCT_DESTROYED
bool scrCBStructDestroyed(void);

// deal with a CALL_DROID_DESTROYED
bool scrCBDroidDestroyed(void);

// deal with a CALL_FEATURE_DESTROYED
bool scrCBFeatureDestroyed(void);

// the last object to be seen for a CALL_OBJ_SEEN
extern BASE_OBJECT* psScrCBObjSeen;

// the object that saw psScrCBObjSeen for a CALL_OBJ_SEEN
extern BASE_OBJECT* psScrCBObjViewer;

// deal with a CALL_OBJ_SEEN
bool scrCBObjSeen(void);

// deal with a CALL_DROID_SEEN
bool scrCBDroidSeen(void);

// deal with a CALL_STRUCT_SEEN
bool scrCBStructSeen(void);

// deal with a CALL_FEATURE_SEEN
bool scrCBFeatureSeen(void);

// deal with a CALL_TRANSPORTER_OFFMAP
bool scrCBTransporterOffMap(void);

// deal with a CALL_TRANSPORTER_LANDED
bool scrCBTransporterLanded(void);

// tell the scripts when a cluster is no longer valid
extern int32_t scrCBEmptyClusterID;
bool scrCBClusterEmpty(void);

// note when a vtol has finished returning to base - used to vanish
// vtols when they are attacking from off map
extern DROID* psScrCBVtolOffMap;
bool scrCBVtolOffMap(void);

/*called when selectedPlayer completes some research*/
bool scrCBResCompleted(void);

/* when a player leaves the game*/
bool scrCBPlayerLeft(void);

// alliance offered.
bool scrCBAllianceOffer(void);
extern uint32_t CBallFrom, CBallTo;

