#pragma once

#include "Base.h"
#include "DroidDef.h"
#include "MathCommon.h"
#include "pieTypes.h"

#include <DirectXMath.h>

#define X_UPDATE 0x1
#define Y_UPDATE 0x2
#define Z_UPDATE 0x4

#define CAM_X_ONLY	X_UPDATE
#define CAM_Y_ONLY	Y_UPDATE
#define CAM_Z_ONLY	Z_UPDATE

#define CAM_X_AND_Y	(X_UPDATE + Y_UPDATE)
#define CAM_X_AND_Z	(X_UPDATE + Z_UPDATE)
#define CAM_Y_AND_Z	(Y_UPDATE + Z_UPDATE)

#define CAM_ALL	(X_UPDATE + Y_UPDATE + Z_UPDATE)

#define ACCEL_CONSTANT			FRACTCONST(64,10)	//((float)6.4)
#define VELOCITY_CONSTANT		FRACTCONST(4,1)		//((float)4.0)
#define ROT_ACCEL_CONSTANT		FRACTCONST(4,1)		//((float)5.0)
#define ROT_VELOCITY_CONSTANT	FRACTCONST(4,1)		//((float)4.0)

#define CAM_X_SHIFT	((VISIBLE_XTILES/2)*128)
#define CAM_Z_SHIFT	((VISIBLE_YTILES/2)*128)

/* The different tracking states */
enum
{
  CAM_INACTIVE,
  CAM_REQUEST,
  CAM_TRACKING,
  CAM_RESET,
  CAM_TRACK_OBJECT,
  CAM_TRACK_LOCATION
};

// We define and use this struct instead of iVector because iVector is 32 bit on pc
// but only 16 bit on Playstation and we definitly need 32 bits for the war camera stuff.
struct iVector32
{
  int32 x, y, z;
};

/* Storage for old viewnagles etc */
struct WARCAM
{
  uint32_t status;
  uint32_t trackClass;
  uint32_t lastUpdate;
  iView oldView;

  DirectX::XMFLOAT3 acceleration;
  DirectX::XMFLOAT3 velocity;
  DirectX::XMFLOAT3 position;

  DirectX::XMFLOAT3 rotation;
  DirectX::XMFLOAT3 rotVel;
  DirectX::XMFLOAT3 rotAccel;

  uint32_t oldDistance;
  BASE_OBJECT* target;
};

/* Externally referenced functions */
void initWarCam(void);
void setWarCamActive(bool status);
bool getWarCamStatus(void);
void camToggleStatus(void);
bool processWarCam(void);
void camToggleInfo(void);
void requestRadarTrack(int32_t x, int32_t y);
bool getRadarTrackingStatus(void);
void toggleRadarAllignment(void);
void camInformOfRotation(iVector* rotation);
BASE_OBJECT* camFindDroidTarget(void);
DROID* getTrackingDroid(void);
int32_t getPresAngle(void);
uint32_t getNumDroidsSelected(void);
void camAllignWithTarget(BASE_OBJECT* psTarget);

extern FRACT accelConstant, velocityConstant, rotAccelConstant, rotVelocityConstant;
uint32_t getTestAngle(void);
void updateTestAngle(void);
#define BEHIND_DROID_DIRECTION(d)	  (360-((d->direction+180)%360))
