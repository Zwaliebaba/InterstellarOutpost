#pragma once

#include "DroidDef.h"
#include "StructureDef.h"

// The pointer to the droid that was just built for a CALL_NEWDROID
extern DROID* psScrCBDroidTaken;
extern DROID* psScrCBNewDroid;
extern STRUCTURE* psScrCBNewDroidFact;

// deal with unit takover(2)
BOOL scrCBDroidTaken(void);

// Deal with a CALL_NEWDROID
BOOL scrCBNewDroid(void);

// the attacker and target for a CALL_ATTACKED
extern BASE_OBJECT* psScrCBAttacker,* psScrCBTarget;

// Deal with a CALL_STRUCT_ATTACKED
BOOL scrCBStructAttacked(void);

// Deal with a CALL_DROID_ATTACKED
BOOL scrCBDroidAttacked(void);

// Deal with a CALL_ATTACKED
BOOL scrCBAttacked(void);

// deal with CALL_BUTTON_PRESSED
BOOL scrCBButtonPressed(void);

// the Droid that was selected for a CALL_DROID_SELECTED
extern DROID* psCBSelectedDroid;

// deal with CALL_DROID_SELECTED
BOOL scrCBDroidSelected(void);

// the object that was last killed for a CALL_OBJ_DESTROYED
extern BASE_OBJECT* psCBObjDestroyed;

// deal with a CALL_OBJ_DESTROYED
BOOL scrCBObjDestroyed(void);

// deal with a CALL_STRUCT_DESTROYED
BOOL scrCBStructDestroyed(void);

// deal with a CALL_DROID_DESTROYED
BOOL scrCBDroidDestroyed(void);

// deal with a CALL_FEATURE_DESTROYED
BOOL scrCBFeatureDestroyed(void);

// the last object to be seen for a CALL_OBJ_SEEN
extern BASE_OBJECT* psScrCBObjSeen;

// the object that saw psScrCBObjSeen for a CALL_OBJ_SEEN
extern BASE_OBJECT* psScrCBObjViewer;

// deal with a CALL_OBJ_SEEN
BOOL scrCBObjSeen(void);

// deal with a CALL_DROID_SEEN
BOOL scrCBDroidSeen(void);

// deal with a CALL_STRUCT_SEEN
BOOL scrCBStructSeen(void);

// deal with a CALL_FEATURE_SEEN
BOOL scrCBFeatureSeen(void);

// deal with a CALL_TRANSPORTER_OFFMAP
BOOL scrCBTransporterOffMap(void);

// deal with a CALL_TRANSPORTER_LANDED
BOOL scrCBTransporterLanded(void);

// tell the scripts when a cluster is no longer valid
extern SDWORD scrCBEmptyClusterID;
BOOL scrCBClusterEmpty(void);

// note when a vtol has finished returning to base - used to vanish
// vtols when they are attacking from off map
extern DROID* psScrCBVtolOffMap;
BOOL scrCBVtolOffMap(void);

/*called when selectedPlayer completes some research*/
BOOL scrCBResCompleted(void);

/* when a player leaves the game*/
BOOL scrCBPlayerLeft(void);

// alliance offered.
BOOL scrCBAllianceOffer(void);
extern UDWORD CBallFrom, CBallTo;

