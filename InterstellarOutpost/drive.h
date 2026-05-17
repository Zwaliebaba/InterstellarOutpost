#define DRIVEFUNCINLINE _inline


extern bool DirectControl;
extern DROID* psDrivenDroid;

// Returns TRUE if drive mode is active.
//
DRIVEFUNCINLINE bool driveModeActive(void) { return DirectControl; }

// Return TRUE if the specified droid is the driven droid.
//
DRIVEFUNCINLINE bool driveIsDriven(DROID* psDroid)
{
  return (DirectControl) && (psDrivenDroid != nullptr) && (psDroid == psDrivenDroid) ? true : false;
}

DRIVEFUNCINLINE bool driveIsFollower(DROID* psDroid)
{
  return (DirectControl) && (psDrivenDroid != nullptr) && (psDroid != psDrivenDroid) && psDroid->selected ? true : false;
}

DRIVEFUNCINLINE DROID* driveGetDriven(void) { return psDrivenDroid; }

void driveInitVars(bool Restart);

bool StartDriverMode(DROID* psOldDroid);
void StopDriverMode(void);
DROID* driveGetDriven(void);
bool driveDroidKilled(DROID* psDroid);
void driveSelectionChanged(void);
void driveNextDriver(void);
void driveUpdate(void);
void driveSetDroidMove(DROID* psDroid);
void setDrivingStatus(bool val);
bool getDrivingStatus(void);
void driveDisableControl(void);
void driveEnableControl(void);
void driveEnableInterface(bool AddReticule);
void driveDisableInterface(void);
bool driveInterfaceEnabled(void);
bool driveControlEnabled(void);
void driveProcessInterfaceButtons(void);
void driveAutoToggle(void);
void driveProcessAquireButton(void);
void driveProcessAquireTarget(void);
void driveMarkTarget(void);
void driveStartBuild(void);
bool driveAllowControl(void);
void driveEnableTactical(void);
void driveDisableTactical(void);
bool driveTacticalActive(void);
void driveTacticalSelectionChanged(void);
void driveProcessRadarInput(int x, int y);
bool driveWasDriving(void);
void driveDisableDriving(void);
void driveRestoreDriving(void);
int32_t driveGetMoveSpeed(void);
int32_t driveGetMoveDir(void);
bool driveSetDirectControl(bool Control);
bool driveSetWasDriving(bool Driving);
