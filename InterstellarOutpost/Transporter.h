/*
 * Transporter.h
 *
 * Functions for the display/functionality of the Transporter
 */

#ifndef _transporter_h
#define _transporter_h

#include "DroidDef.h"
#include "Widget.h"

#define IDTRANS_FORM			9000	//The Transporter base form
#define IDTRANS_CONTENTFORM		9003	//The Transporter Contents form
#define IDTRANS_DROIDS			9006	//The Droid base form
#define IDTRANS_LAUNCH			9010	//The Transporter Launch button
#define	IDTRANS_CAPACITY		9500	//The Transporter capacity label

//initialises Transporter variables
void initTransporters(void);
// Refresh the transporter screen.
bool intRefreshTransporter(void);
/*Add the Transporter Interface*/
bool intAddTransporter(DROID* psSelected, bool offWorld);
/* Remove the Transporter widgets from the screen */
void intRemoveTrans(void);
void intRemoveTransNoAnim(void);
/* Process return codes from the Transporter Screen*/
void intProcessTransporter(uint32_t id);

/*Adds a droid to the transporter, removing it from the world*/
void transporterAddDroid(DROID* psTransporter, DROID* psDroidToAdd);
/*check to see if the droid can fit on the Transporter - return TRUE if fits*/
bool checkTransporterSpace(DROID* psTransporter, DROID* psAssigned);
/*calculates how much space is remaining on the transporter - allows droids to take 
up different amount depending on their body size - currently all are set to one!*/
uint32_t calcRemainingCapacity(DROID* psTransporter);

/*launches the defined transporter to the offworld map*/
bool launchTransporter(DROID* psTransporter);

/*checks how long the transporter has been travelling to see if it should 
have arrived - returns TRUE when there*/
bool updateTransporter(DROID* psTransporter);

// Order all selected droids to embark all avaialable transporters.
bool OrderDroidsToEmbark(void);
// Order a single droid to embark any available transporters.
bool OrderDroidToEmbark(DROID* psDroid);

void intUpdateTransCapacity(WIDGET* psWidget, struct W_CONTEXT* psContext);

/* Remove the Transporter Launch widget from the screen*/
void intRemoveTransporterLaunch(void);

//process the launch transporter button click
void processLaunchTransporter(void);

int32_t bobTransporterHeight(void);

/*This is used to display the transporter button and capacity when at the home base ONLY*/
bool intAddTransporterLaunch(DROID* psDroid);

/* set current transporter (for script callbacks) */
void transporterSetScriptCurrent(DROID* psTransporter);

/* get current transporter (for script callbacks) */
DROID* transporterGetScriptCurrent(void);

/* check whether transporter on mission */
//extern BOOL transporterOnMission( void );

/*called when a Transporter has arrived back at the LZ when sending droids to safety*/
void resetTransporter(DROID* psTransporter);

/* get time transporter launch button was pressed */
uint32_t transporterGetLaunchTime(void);

/*set the time for the Launch*/
void transporterSetLaunchTime(uint32_t time);

void flashMissionButton(uint32_t buttonID);
void stopMissionButtonFlash(uint32_t buttonID);
/*checks the order of the droid to see if its currenly flying*/
bool transporterFlying(DROID* psTransporter);
//initialise the flag to indicate the first transporter has arrived - set in startMission()
void initFirstTransporterFlag(void);

#endif
