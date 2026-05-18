#include "pch.h"
#include "aud.h"
#include "tracklib.h"
#include <new>

#define	NO_SAMPLE				(-2)

#define	AUDIO_SAMPLE_HEAP_INIT	1000

#define	AUDIO_SAMPLE_HEAP_EXT	10

#define	MAX_SAME_SAMPLES		2

#define	AUDIO_QUEUE_SIZE		30

#define	LOWERED_VOL				(AUDIO_VOL_MAX/4)

struct SDWVEC3D
{
  int32_t x, y, z;
};

static AUDIO_SAMPLE* g_psSampleList = nullptr;
static AUDIO_SAMPLE* g_psSampleQueue = nullptr;

static bool g_bAudioEnabled = false;
static bool g_bAudioPaused = false;
static bool g_bStopAll = false;

static AUDIO_SAMPLE g_sPreviousSample = {NO_SAMPLE, SAMPLE_COORD_INVALID, SAMPLE_COORD_INVALID, SAMPLE_COORD_INVALID};

static int32_t g_i3DVolume = AUDIO_VOL_MAX;

static CRITICAL_SECTION critSecAudio;

bool audio_Disabled(void) { return !g_bAudioEnabled; }

bool audio_Init(HWND hWnd, bool bEnabled, AUDIO_CALLBACK pStopTrackCallback)
{
  /* if audio not enabled return TRUE to carry on game without audio */
  if (bEnabled == false)
  {
    g_bAudioEnabled = false;
    return true;
  }

  /* init audio system */
  g_bAudioEnabled = sound_Init(hWnd, MAX_SAME_SAMPLES);

  if (g_bAudioEnabled == true)
  {
    sound_SetStoppedCallback(pStopTrackCallback);

    InitializeCriticalSection(&critSecAudio);

    return true;
  }
  return false;
}

bool audio_Shutdown()
{
  AUDIO_SAMPLE *psSampleTemp = nullptr;

  /* if audio not enabled return TRUE to carry on game without audio */
  if (g_bAudioEnabled == false)
    return true;

  sound_StopAll();

  bool bOK = sound_Shutdown();

  /* empty sample heap */
  EnterCriticalSection(&critSecAudio);

  /* empty sample list */
  AUDIO_SAMPLE* psSample = g_psSampleList;
  while (psSample != nullptr)
  {
    psSampleTemp = psSample->psNext;
    delete psSample;
    psSample = psSampleTemp;
  }

  /* empty sample queue */
  psSample = g_psSampleQueue;
  while (psSample != nullptr)
  {
    psSampleTemp = psSample->psNext;
    delete psSample;
    psSample = psSampleTemp;
  }

  LeaveCriticalSection(&critSecAudio);

  g_psSampleList = nullptr;
  g_psSampleQueue = nullptr;

  DeleteCriticalSection(&critSecAudio);

  return bOK;
}

void audio_PlayPreviousQueueTrack(void)
{
  if (g_sPreviousSample.iTrack != NO_SAMPLE)
    audio_PlayTrack(g_sPreviousSample.iTrack);
}

bool audio_GetPreviousQueueTrackPos(int32_t* iX, int32_t* iY, int32_t* iZ)
{
  if (g_sPreviousSample.x != SAMPLE_COORD_INVALID && g_sPreviousSample.y != SAMPLE_COORD_INVALID && g_sPreviousSample.z !=
    SAMPLE_COORD_INVALID)
  {
    *iX = g_sPreviousSample.x;
    *iY = g_sPreviousSample.y;
    *iZ = g_sPreviousSample.z;
    return true;
  }
  *iX = *iY = *iZ;
  return false;
}

static void audio_AddSampleToHead(AUDIO_SAMPLE** ppsSampleList, AUDIO_SAMPLE* psSample)
{
  EnterCriticalSection(&critSecAudio);
  psSample->psNext = (*ppsSampleList);
  psSample->psPrev = nullptr;
  if ((*ppsSampleList) != nullptr)
    (*ppsSampleList)->psPrev = psSample;
  (*ppsSampleList) = psSample;
  LeaveCriticalSection(&critSecAudio);
}

static void audio_AddSampleToTail(AUDIO_SAMPLE** ppsSampleList, AUDIO_SAMPLE* psSample)
{
  EnterCriticalSection(&critSecAudio);

  if ((*ppsSampleList) == nullptr)
    (*ppsSampleList) = psSample;
  else
  {
    AUDIO_SAMPLE* psSampleTail = (*ppsSampleList);
    while (psSampleTail->psNext != nullptr)
      psSampleTail = psSampleTail->psNext;
    psSampleTail->psNext = psSample;
    psSample->psPrev = psSampleTail;
    psSample->psNext = nullptr;
  }

  LeaveCriticalSection(&critSecAudio);
}

/*
 * audio_RemoveSample
 *
 * Removes sample from list but doesn't free its memory
 */

static void audio_RemoveSample(AUDIO_SAMPLE** ppsSampleList, AUDIO_SAMPLE* psSample)
{
  if (psSample == nullptr)
    return;

  EnterCriticalSection(&critSecAudio);
  if (psSample == (*ppsSampleList))
  /* first sample in list */
    (*ppsSampleList) = psSample->psNext;
  else
  {
    if (psSample->psPrev != nullptr)
      psSample->psPrev->psNext = psSample->psNext;
    if (psSample->psNext != nullptr)
      psSample->psNext->psPrev = psSample->psPrev;
  }

  /* set sample pointers NULL for safety */
  psSample->psPrev = nullptr;
  psSample->psNext = nullptr;

  LeaveCriticalSection(&critSecAudio);
}

static bool audio_CheckSameQueueTracksPlaying(int32_t iTrack)
{
  bool bOK = true;

  /* return if audio not enabled */
  if (g_bAudioEnabled == false || g_bAudioPaused == true)
    return true;

  int32_t iCount = 0;

  /* loop through queue sounds and check whether too many already in it */
  AUDIO_SAMPLE* psSample = g_psSampleQueue;
  while (psSample != nullptr)
  {
    if (psSample->iTrack == iTrack)
      iCount++;

    if (iCount > MAX_SAME_SAMPLES)
    {
      bOK = false;
      break;
    }

    psSample = psSample->psNext;
  }

  return bOK;
}

AUDIO_SAMPLE* audio_QueueSample(int32_t iTrack)
{
  AUDIO_SAMPLE* psSample = nullptr;

  printf("audio_queuesample called - track=%d\n", iTrack);

  /* return if audio not enabled */
  if (g_bAudioEnabled == false || g_bAudioPaused == true || g_bStopAll == true)
    return nullptr;

  ASSERT_TEXT(sound_CheckTrack( iTrack ) == true, "audio_QueueSample: track %i outside limits\n", iTrack);

  /* reject track if too many of same ID already in queue */
  if (audio_CheckSameQueueTracksPlaying(iTrack) == false)
    return nullptr;

  printf("audio_queuetrack called1\n");
  psSample = new(std::nothrow) AUDIO_SAMPLE();

  if (psSample != nullptr)
  {
    memset(psSample, 0, sizeof(AUDIO_SAMPLE));
    psSample->iTrack = iTrack;
    psSample->x = SAMPLE_COORD_INVALID;
    psSample->y = SAMPLE_COORD_INVALID;
    psSample->z = SAMPLE_COORD_INVALID;
    psSample->bRemove = false;

    /* add to queue */
    audio_AddSampleToTail(&g_psSampleQueue, psSample);
  }

  return psSample;
}

void audio_QueueTrack(int32_t iTrack)
{
  /* return if audio not enabled */
  if (g_bAudioEnabled == false || g_bAudioPaused == true || g_bStopAll == true)
    return;

  AUDIO_SAMPLE* psSample = audio_QueueSample(iTrack);
}

/*
 * audio_QueueTrackMinDelay
 *
 * Will only play track if iMinDelay has elapsed since track last finished
 */

void audio_QueueTrackMinDelay(int32_t iTrack, uint32_t iMinDelay)
{
  /* return if audio not enabled */
  if (g_bAudioEnabled == false || g_bAudioPaused == true)
    return;

  uint32_t iDelay = sound_GetGameTime() - sound_GetTrackTimeLastFinished(iTrack);

  if (iDelay > iMinDelay)
  {
    AUDIO_SAMPLE* psSample = audio_QueueSample(iTrack);

    if (psSample != nullptr)
      sound_SetTrackTimeLastFinished(iTrack, sound_GetGameTime());
  }
}

void audio_QueueTrackMinDelayPos(int32_t iTrack, uint32_t iMinDelay, int32_t iX, int32_t iY, int32_t iZ)
{
  /* return if audio not enabled */
  if (g_bAudioEnabled == false || g_bAudioPaused == true)
    return;

  uint32_t iDelay = sound_GetGameTime() - sound_GetTrackTimeLastFinished(iTrack);

  if (iDelay > iMinDelay)
  {
    AUDIO_SAMPLE* psSample = audio_QueueSample(iTrack);

    if (psSample != nullptr)
    {
      sound_SetTrackTimeLastFinished(iTrack, sound_GetGameTime());
      psSample->x = iX;
      psSample->y = iY;
      psSample->z = iZ;
    }
  }
}

void audio_QueueTrackPos(int32_t iTrack, int32_t iX, int32_t iY, int32_t iZ)
{
  /* return if audio not enabled */
  if (g_bAudioEnabled == false || g_bAudioPaused == true)
    return;

  AUDIO_SAMPLE* psSample = audio_QueueSample(iTrack);
  if (psSample != nullptr)
  {
    psSample->x = iX;
    psSample->y = iY;
    psSample->z = iZ;
  }
}

void audio_UpdateQueue(void)
{
  /* return if audio not enabled */
  if (g_bAudioEnabled == false || g_bAudioPaused == true)
    return;

  if (sound_QueueSamplePlaying() == true)
  /* lower volume whilst playing queue audio */
    audio_Set3DVolume(LOWERED_VOL);
  else
  {
    /* set full global volume */
    audio_Set3DVolume(AUDIO_VOL_MAX);

    /* check queue for members */
    if (g_psSampleQueue != nullptr)
    {
      /* remove queue head */
      AUDIO_SAMPLE* psSample = g_psSampleQueue;
      audio_RemoveSample(&g_psSampleQueue, psSample);

      /* add sample to list if able to play */
      if (sound_Play2DTrack(psSample, true) == true)
      {
        audio_AddSampleToHead(&g_psSampleList, psSample);

        /* update last queue sound coords */
        if (psSample->x != SAMPLE_COORD_INVALID && psSample->y != SAMPLE_COORD_INVALID && psSample->z != SAMPLE_COORD_INVALID)
        {
          g_sPreviousSample.x = psSample->x;
          g_sPreviousSample.y = psSample->y;
          g_sPreviousSample.z = psSample->z;
        }
      }
      else
      {
        DebugTrace("audio_UpdateQueue: couldn't play sample\n");
        delete psSample;
      }
    }
  }
}

bool audio_Update(void)
{
  SDWVEC3D vecPlayer;
  int32_t iA;

  /* if audio not enabled return TRUE to carry on game without audio */
  if (g_bAudioEnabled == false)
    return true;

  audio_UpdateQueue();

  /* get player position */
  if (audio_Display3D() == true)
    audio_Get3DPlayerPos(&vecPlayer.x, &vecPlayer.y, &vecPlayer.z);
  else
    audio_Get2DPlayerPos(&vecPlayer.x, &vecPlayer.y, &vecPlayer.z);

  sound_SetPlayerPos(vecPlayer.x, vecPlayer.y, vecPlayer.z);

  audio_Get3DPlayerRotAboutVerticalAxis(&iA);
  sound_SetPlayerOrientation(0, 0, iA);

  /* loop through 3D sounds and remove if finished or update position */
  AUDIO_SAMPLE* psSample = g_psSampleList;
  while (psSample != nullptr)
  {
    /* remove finished samples from list */
    if (psSample->bRemove == true)
    {
      AUDIO_SAMPLE* psSampleTemp = psSample->psNext;
      audio_RemoveSample(&g_psSampleList, psSample);
      delete psSample;
      psSample = psSampleTemp;
    }
    /* check looping sound callbacks for finished condition */
    else
    {
      if (psSample->psObj != nullptr)
      {
        if (audio_ObjectDead(psSample->psObj) || (psSample->pCallback != nullptr && (psSample->pCallback)(psSample) == false))
        {
          sound_StopTrack(psSample);
          psSample->psObj = nullptr;
        }
        else
        /* update sample position */
        {
          audio_GetObjectPos(psSample->psObj, &psSample->x, &psSample->y, &psSample->z);
          sound_SetObjectPosition(psSample->iSample, psSample->x, psSample->y, psSample->z);
        }
      }

      /* next sample */
      psSample = psSample->psNext;
    }
  }

  sound_Update();

  return true;
}

void* audio_LoadTrackFromBuffer(uint8_t* pBuffer, uint32_t udwSize)
{
  /* if audio not enabled return TRUE to carry on game without audio */
  if (g_bAudioEnabled == false)
    return nullptr;

  return sound_LoadTrackFromBuffer(pBuffer, udwSize);
}

// Routine to convert wav filename into a track number
//
//  ... This is really not going to be practical on the PSX is it?
//
//    What is the point of all the scripts storing .WAV file names like: "Incoming Intelligence Report-22hz Mon.wav"
//	when all that is required is a single byte saying which sound effect is required.
//
//  A typical example of using 50 times the amount of memory that is needed.
//   ... bloody PC programmers they're spoiled !
//
//  
//
bool audio_SetTrackVals(char szFileName[], bool bLoop, int* piID, int iVol, int iPriority, int iAudibleRadius, int VagID)
{

  /* if audio not enabled return TRUE to carry on game without audio */
  if (g_bAudioEnabled == false)
    return true;

  /* get track pointer from resource */
  auto psTrack = static_cast<TRACK*>(resGetData("WAV", szFileName));

  if (psTrack == nullptr)
  {
    DebugTrace("audio_SetTrackVals: track {} resource not found\n", szFileName);
    return false;
  }
  /* get current ID or spare one */
  if (audio_GetIDFromStr(szFileName, piID) == false)
    *piID = sound_GetAvailableID();

  if (*piID == SAMPLE_NOT_ALLOCATED)
  {
    DebugTrace("audio_SetTrackVals: couldn't get spare track ID\n");
    return false;
  }
  return sound_SetTrackVals(psTrack, bLoop, *piID, iVol, iPriority, iAudibleRadius, VagID);
}

bool audio_SetTrackValsHashName(uint32_t hash, bool bLoop, int iTrack, int iVol, int iPriority, int iAudibleRadius, int VagID)
{
  /* if audio not enabled return TRUE to carry on game without audio */
  if (g_bAudioEnabled == false)
    return true;

  /* get track pointer from resource */
  auto psTrack = static_cast<TRACK*>(resGetDataFromHash("WAV", hash));

  if (psTrack == nullptr)
    return false;
  return sound_SetTrackVals(psTrack, bLoop, iTrack, iVol, iPriority, iAudibleRadius, VagID);
}

void audio_ReleaseTrack(const TRACK* psTrack)
{
  /* return if audio not enabled */
  if (g_bAudioEnabled == false)
    return;

  sound_ReleaseTrack(psTrack);
}

/*
 * audio_CheckSame3DTracksPlaying
 *
 * Reject samples if too many already playing in same area
 */

static bool audio_CheckSame3DTracksPlaying(int32_t iTrack, int32_t iX, int32_t iY, int32_t iZ)
{
  bool bOK = true;

  /* return if audio not enabled */
  if (g_bAudioEnabled == false || g_bAudioPaused == true)
    return true;

  int32_t iCount = 0;

  /* loop through 3D sounds and check whether too many already in earshot */
  AUDIO_SAMPLE* psSample = g_psSampleList;
  while (psSample != nullptr)
  {
    if (psSample->iTrack == iTrack)
    {
      int32_t iDx = iX - psSample->x;
      int32_t iDy = iY - psSample->y;
      int32_t iDz = iZ - psSample->z;
      int32_t iDistSq = (iDx * iDx) + (iDy * iDy) + (iDz * iDz);
      int32_t iRad = sound_GetTrackAudibleRadius(iTrack);
      int32_t iMaxDistSq = iRad * iRad;

      if (iDistSq < iMaxDistSq)
        iCount++;

      if (iCount > MAX_SAME_SAMPLES)
      {
        bOK = false;
        break;
      }
    }

    psSample = psSample->psNext;
  }

  return bOK;
}

static bool audio_Play3DTrack(int32_t iX, int32_t iY, int32_t iZ, int iTrack, void* psObj, AUDIO_CALLBACK pUserCallback)
{
  AUDIO_SAMPLE* psSample;

  /* if audio not enabled return TRUE to carry on game without audio */
  if (g_bAudioEnabled == false || g_bAudioPaused == true || g_bStopAll == true)
    return false;

  if (audio_CheckSame3DTracksPlaying(iTrack, iX, iY, iZ) == false)
    return false;

  psSample = new(std::nothrow) AUDIO_SAMPLE();
  if (psSample == nullptr)
    return false;
  /* setup sample */
  memset(psSample, 0, sizeof(AUDIO_SAMPLE));
  psSample->iTrack = iTrack;
  psSample->x = iX;
  psSample->y = iY;
  psSample->z = iZ;
  psSample->bRemove = false;
  psSample->psObj = psObj;
  psSample->pCallback = pUserCallback;

  /* add sample to list if able to play */
  if (sound_Play3DTrack(psSample) == true)
  {
    audio_AddSampleToHead(&g_psSampleList, psSample);
    return true;
  }
  DebugTrace("audio_Play3DTrack: couldn't play sample\n");
  delete psSample;
  return false;
}

bool audio_PlayStaticTrack(int32_t iMapX, int32_t iMapY, int iTrack)
{
  int32_t iX, iY, iZ;

  /* if audio not enabled return TRUE to carry on game without audio */
  if (g_bAudioEnabled == false)
    return false;

  audio_GetStaticPos(iMapX, iMapY, &iX, &iY, &iZ);
  return audio_Play3DTrack(iX, iY, iZ, iTrack, nullptr, nullptr);
}

bool audio_PlayObjStaticTrack(void* psObj, int iTrack)
{
  int32_t iX, iY, iZ;

  /* if audio not enabled return TRUE to carry on game without audio */
  if (g_bAudioEnabled == false)
    return false;

  audio_GetObjectPos(psObj, &iX, &iY, &iZ);
  return audio_Play3DTrack(iX, iY, iZ, iTrack, psObj, nullptr);
}

bool audio_PlayObjStaticTrackCallback(void* psObj, int iTrack, AUDIO_CALLBACK pUserCallback)
{
  int32_t iX, iY, iZ;

  /* if audio not enabled return TRUE to carry on game without audio */
  if (g_bAudioEnabled == false)
    return false;

  audio_GetObjectPos(psObj, &iX, &iY, &iZ);
  return audio_Play3DTrack(iX, iY, iZ, iTrack, psObj, pUserCallback);
}

bool audio_PlayObjDynamicTrack(void* psObj, int iTrack, AUDIO_CALLBACK pUserCallback)
{
  int32_t iX, iY, iZ;

  /* if audio not enabled return TRUE to carry on game without audio */
  if (g_bAudioEnabled == false)
    return false;

  audio_GetObjectPos(psObj, &iX, &iY, &iZ);
  return audio_Play3DTrack(iX, iY, iZ, iTrack, psObj, pUserCallback);
}

bool audio_PlayStream(const char szFileName[], int32_t iVol, AUDIO_CALLBACK pUserCallback)
{
  AUDIO_SAMPLE* psSample;

  /* if audio not enabled return TRUE to carry on game without audio */
  if (g_bAudioEnabled == false)
    return false;

  psSample = new(std::nothrow) AUDIO_SAMPLE();

  if (psSample != nullptr)
  {
    memset(psSample, 0, sizeof(AUDIO_SAMPLE));
    psSample->pCallback = pUserCallback;
    psSample->bRemove = false;

    audio_Set3DVolume(AUDIO_VOL_MAX);
    if (sound_PlayStream(psSample, szFileName, iVol) == true)
      return true;
  }

  return false;
}

void audio_StopObjTrack(void* psObj, int iTrack)
{
  /* return if audio not enabled */
  if (g_bAudioEnabled == false || g_bStopAll == true)
    return;

  /* find sample */
  AUDIO_SAMPLE* psSample = g_psSampleList;
  while (psSample != nullptr)
  {
    if (psSample->psObj == psObj && psSample->iTrack == iTrack)
      break;

    /* get next sample from hash table */
    psSample = psSample->psNext;
  }

  if (psSample != nullptr)
    sound_StopTrack(psSample);
}

/*
 * audio_PlayTrack
 *
 * Play immediate 2D FX track
 */

void audio_PlayTrack(int iTrack)
{
  AUDIO_SAMPLE* psSample;

  /* return if audio not enabled */
  if (g_bAudioEnabled == false || g_bAudioPaused == true || g_bStopAll == true)
    return;


  psSample = new(std::nothrow) AUDIO_SAMPLE();
  if (psSample != nullptr)
  {
    /* setup sample */
    memset(psSample, 0, sizeof(AUDIO_SAMPLE));
    psSample->iTrack = iTrack;
    psSample->bRemove = false;

    /* add sample to list if able to play */
    if (sound_Play2DTrack(psSample, false) == true)
      audio_AddSampleToHead(&g_psSampleList, psSample);
    else
    {
      DebugTrace("audio_PlayTrack: couldn't play sample\n");
      delete psSample;
    }
  }
}

void audio_StopTrack(int iTrack)
{
  /* return if audio not enabled */
  if (g_bAudioEnabled == false)
    return;

  iTrack;
}

void audio_SetTrackPan(int iTrack, int iPan)
{
  /* return if audio not enabled */
  if (g_bAudioEnabled == false)
    return;

  iTrack;
  iPan;
}

void audio_SetTrackVol(int _iTrack, int _iVol)
{
}

void audio_SetTrackFreq(int iTrack, int iFreq)
{
}

void audio_PauseAll(void)
{
  g_bAudioPaused = true;

  sound_PauseAll();
}

void audio_ResumeAll(void)
{
  /* return if audio not enabled */
  if (g_bAudioEnabled == false)
    return;

  g_bAudioPaused = false;

  sound_ResumeAll();
}

void audio_StopAll(void)
{
  /* return if audio not enabled */
  if (g_bAudioEnabled == false)
    return;

  DebugTrace ("audio_StopAll called\n");

  g_bStopAll = true;

  /* stop and free all active samples immediately */
  AUDIO_SAMPLE* psSample = g_psSampleList;
  while (psSample != nullptr)
  {
    AUDIO_SAMPLE* psSampleTemp = psSample->psNext;
    sound_StopTrack(psSample);
    delete psSample;
    psSample = psSampleTemp;
  }
  g_psSampleList = nullptr;

  /* empty sample queue */
  psSample = g_psSampleQueue;
  while (psSample != nullptr)
  {
    AUDIO_SAMPLE* psSampleTemp = psSample->psNext;
    delete psSample;
    psSample = psSampleTemp;
  }
  g_psSampleQueue = nullptr;

  g_bStopAll = false;

  DebugTrace("audio_StopAll done\n");
}

void audio_CheckAllUnloaded() { sound_CheckAllUnloaded(); }

LPDIRECTSOUND audio_GetDirectSoundObj(void)
{
  /* return if audio not enabled */
  if (g_bAudioEnabled == false)
    return nullptr;

  return sound_GetDirectSoundObj();
}

int32_t audio_GetTrackID(char szFileName[])
{
  /* return if audio not enabled */
  if (g_bAudioEnabled == false)
    return SAMPLE_NOT_FOUND;
  auto psTrack = static_cast<TRACK*>(resGetData("WAV", szFileName));

  if (psTrack == nullptr)
    return SAMPLE_NOT_FOUND;
  int32_t iID = sound_GetTrackID(psTrack);
  return iID;
}

int32_t audio_GetTrackIDFromHash(uint32_t hash)
{
  /* return if audio not enabled */
  if (g_bAudioEnabled == false)
    return SAMPLE_NOT_FOUND;
  auto psTrack = static_cast<TRACK*>(resGetDataFromHash("WAV", hash));

  if (psTrack == nullptr)
    return SAMPLE_NOT_FOUND;
  int32_t iID = sound_GetTrackID(psTrack);
  return iID;
}

int32_t audio_GetAvailableID(void)
{
  /* return if audio not enabled */
  if (g_bAudioEnabled == false)
    return 0;
  return sound_GetAvailableID();
}

int32_t audio_Get3DVolume(void) { return g_i3DVolume; }

void audio_Set3DVolume(int32_t iVol) { g_i3DVolume = iVol; }

/*
 * audio_GetMixVol
 *
 * iVol and audio_Get3DVolume need to be scaled by AUDIO_VOL_RANGE
 */

int32_t audio_GetMixVol(int32_t iVol)
{
  int32_t iMixVol = (iVol * sound_GetMaxVolume() * audio_Get3DVolume()) / (AUDIO_VOL_RANGE * AUDIO_VOL_RANGE);
  return iMixVol;
}

/*
 * audio_GetSampleMixVol
 *
 * iVol, audio_Get3DVolume and sound_GetTrackVolume all need to be scaled
 * by AUDIO_VOL_RANGE
 */

int32_t audio_GetSampleMixVol(AUDIO_SAMPLE* psSample, int32_t iVol, bool bScale3D)
{
  int32_t iMixVol = iVol * sound_GetMaxVolume() / AUDIO_VOL_RANGE;
  iMixVol = iMixVol * sound_GetTrackVolume(psSample->iTrack) / AUDIO_VOL_RANGE;
  if (bScale3D)
    iMixVol = iMixVol * audio_Get3DVolume() / AUDIO_VOL_RANGE;

  return iMixVol;
}
