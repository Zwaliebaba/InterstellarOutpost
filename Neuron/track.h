#pragma once

#ifndef MAX_STR
	#define	MAX_STR			255
#endif

#define	MIN_PITCH				0
#define	MAX_PITCH				127
#define	CENTER_PITCH			(MAX_PITCH-MIN_PITCH)/2

#define	SAMPLE_NOT_ALLOCATED	-1
#define	NO_MAX_SAME_SAMPLES		-2
#define	SAMPLE_NOT_FOUND		-3
#define	SAMPLE_GROUP_NOT_SET	-4
#define	SAMPLE_COORD_INVALID	-5

#define	AUDIO_PAN_MIN			0L
#define	AUDIO_PAN_MAX			100L
#define AUDIO_PAN_RANGE			(AUDIO_PAN_MAX-AUDIO_PAN_MIN)
#define	AUDIO_VOL_MIN			0L
#define	AUDIO_VOL_MAX			100L
#define	AUDIO_VOL_RANGE			(AUDIO_VOL_MAX-AUDIO_VOL_MIN)

/* enums */

/* forward definitions
 */

struct AUDIO_SAMPLE;

/* typedefs
 */

using SAMPLEVALIDFUNC = bool(*)(struct AUDIO_SAMPLE* psSample);
using AUDIO_CALLBACK = bool(*)(struct AUDIO_SAMPLE* psSample);

/* structs */

struct AUDIO_SAMPLE
{
  int32_t iTrack;
  int32_t iSample;
  int32_t x, y, z;
  int32_t iLoops;
  bool bRemove;
  AUDIO_CALLBACK pCallback;
  void* psObj;
  struct AUDIO_SAMPLE* psPrev;
  struct AUDIO_SAMPLE* psNext;
};

struct TRACK
{
  bool bLoop;
  int32_t iVol;
  int32_t iPriority;
  int32_t iAudibleRadius;
  int32_t iTime;					/* duration in milliseconds */
  uint32_t iTimeLastFinished;		/* time last finished in ms */
  uint32_t iNumPlaying;
  bool bMemBuffer;				/* memory buffer flag       */
  bool bCompressed;			/* compression data flag    */
  void* pMem;					/* pointer to audio data    */
  char* pName;					// resource name of the track
  uint32_t resID;					// hashed name of the WAV
};

/* functions
 */

bool sound_Init(HWND hWnd, int32_t iMaxSameSamples);
bool sound_Shutdown();

bool sound_LoadTrackFromFile(char szFileName[]);
void* sound_LoadTrackFromBuffer(uint8_t* pBuffer, uint32_t udwSize);
bool sound_SetTrackVals(TRACK* psTrack, bool bLoop, int32_t iTrack, int32_t iVol, int32_t iPriority, int32_t iAudibleRadius, int32_t VagID);
bool sound_ReleaseTrack(const TRACK* psTrack);

void sound_StopTrack(AUDIO_SAMPLE* psSample);
void sound_PauseTrack(AUDIO_SAMPLE* psSample);
void sound_UpdateSample(AUDIO_SAMPLE* psSample);
void sound_CheckSample(AUDIO_SAMPLE* psSample);
void sound_CheckAllUnloaded(void);

bool sound_CheckTrack(int32_t iTrack);

int32_t sound_GetTrackTime(int32_t iTrack);
int32_t sound_GetTrackPriority(int32_t iTrack);
int32_t sound_GetTrackAudibleRadius(int32_t iTrack);
int32_t sound_GetTrackVolume(int32_t iTrack);
char* sound_GetTrackName(int32_t iTrack);
uint32_t sound_GetTrackHashName(int32_t iTrack);

bool sound_TrackLooped(int32_t iTrack);
int32_t sound_TrackAudibleRadius(int32_t iTrack);
void sound_SetCallbackFunction(void* fn);

bool sound_Play2DTrack(AUDIO_SAMPLE* psSample, bool bQueued);
bool sound_Play3DTrack(AUDIO_SAMPLE* psSample);
void sound_PlayWithCallback(AUDIO_SAMPLE* psSample, int32_t iCurTime, AUDIO_CALLBACK pDoneFunc);
void sound_FinishedCallback(AUDIO_SAMPLE* psSample);

bool sound_GetSystemActive(void);
int32_t sound_GetTrackID(TRACK* psTrack);
int32_t sound_GetAvailableID(void);
int32_t sound_GetNumPlaying(int32_t iTrack);

int32_t sound_GetGlobalVolume(void);
void sound_SetGlobalVolume(int32_t iVol);

void sound_SetStoppedCallback(AUDIO_CALLBACK pStopTrackCallback);

uint32_t sound_GetTrackTimeLastFinished(int32_t iTrack);
void sound_SetTrackTimeLastFinished(int32_t iTrack, uint32_t iTime);
