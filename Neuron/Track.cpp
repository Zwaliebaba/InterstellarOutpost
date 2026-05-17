#include "pch.h"
#include "priority.h"
#include "tracklib.h"

/* defines */

#define	MAX_TRACKS			(600)

/* static global variables */

/* array of pointers to sound effects */
static std::vector<TRACK*> g_apTrack;

/* number of tracks loaded */
static int32_t g_iCurTracks = 0;

static int32_t g_iSamples = 0;
static int32_t g_iMaxSamples;
static int32_t g_iMaxSameSamples;

/* flag set when system is active (for callbacks etc) */
static bool g_bSystemActive = false;

static bool g_bDevVolume = false;

static AUDIO_CALLBACK g_pStopTrackCallback = nullptr;

bool sound_CheckDevice(void)
{
  WAVEOUTCAPS waveCaps;

  /* check wave out device(s) present */
  if (waveOutGetNumDevs() == 0)
  {
    DebugTrace("sound_CheckDevice: error in waveOutGetNumDevs\n");
    return false;
  }

  /* default to using first device: check volume control caps */
  MMRESULT mmRes = waveOutGetDevCaps(0, &waveCaps, sizeof(WAVEOUTCAPS));
  if (mmRes != MMSYSERR_NOERROR)
  {
    DebugTrace("sound_CheckDevice: error in waveOutGetDevCaps\n");
    return false;
  }

  /* verify device supports volume changes */
  if (waveCaps.dwSupport & WAVECAPS_VOLUME)
    return true;
  DebugTrace("sound_CheckDevice: wave out device doesn't support volume changes\n");
  return false;
}

bool sound_Init(HWND hWnd, int32_t iMaxSameSamples)
{

  hWnd;
  g_iMaxSameSamples = iMaxSameSamples;

  g_iCurTracks = 0;

  g_bDevVolume = sound_CheckDevice();


  if (sound_InitLibrary() == false)
  {
    DebugTrace("Cannot init sound library\n");
    return false;
  }

  /* init audio array */
  g_apTrack.assign(MAX_TRACKS, nullptr);

  /* set system active flag for callbacks */
  g_bSystemActive = true;

  return true;
}

bool sound_Shutdown()
{
  g_apTrack.clear();

  /* set inactive flag to prevent callbacks coming after shutdown */
  g_bSystemActive = false;

  sound_ShutdownLibrary();

  return true;
}

bool sound_GetSystemActive(void) { return g_bSystemActive; }

/*
 * Vag ID is just used on PSX
 * szFileName just used on PC
 */

bool sound_SetTrackVals(TRACK* psTrack, bool bLoop, int32_t iTrack, int32_t iVol, int32_t iPriority, int32_t iAudibleRadius, int32_t VagID)
{
  ASSERT_TEXT(iPriority>=LOW_PRIORITY && iPriority<=HIGH_PRIORITY, "sound_CreateTrack: priority %i out of bounds\n", iPriority);

  /* add to sound array */
  if (iTrack < MAX_TRACKS)
  {
    if (g_apTrack[iTrack] != nullptr)
    {
      Fatal("sound_SetTrackVals: track {} already set\n", iTrack);
    }

    /* set track members */
    psTrack->bLoop = bLoop;
    psTrack->iVol = iVol;
    psTrack->iPriority = iPriority;
    psTrack->iAudibleRadius = iAudibleRadius;
    psTrack->iTimeLastFinished = 0;
    psTrack->iNumPlaying = 0;

    /* set global */
    g_apTrack[iTrack] = psTrack;

    /* increment current sound */
    g_iCurTracks++;

    return true;
  }

  return false;
}

bool sound_AddTrack(TRACK* pTrack)
{
  /* add to sound array */
  if (g_iCurTracks < MAX_TRACKS)
  {
    /* set pointer in table */
    g_apTrack[g_iCurTracks] = pTrack;

    /* increment current sound */
    g_iCurTracks++;

    return true;
  }
  Fatal("sound_AddTrack: all tracks used: increase MAX_TRACKS\n");
  return false;
}

void* sound_LoadTrackFromBuffer(uint8_t* pBuffer, uint32_t udwSize)
{

  /* allocate track */
  TRACK* pTrack = static_cast<TRACK*>(malloc(sizeof(TRACK)));

  if (pTrack == nullptr)
  {
    Fatal("sound_LoadTrackFromBuffer: couldn't allocate memory\n");
    return nullptr;
  }
  pTrack->bMemBuffer = true;
  pTrack->pName = static_cast<char*>(malloc(strlen(GetLastResourceFilename()) + 1));
  if (pTrack->pName == nullptr)
  {
    Fatal("sound_LoadTrackFromBuffer: couldn't allocate memory\n");
    free(pTrack);
    return nullptr;
  }
  strcpy(pTrack->pName, GetLastResourceFilename());
  pTrack->resID = GetLastHashName();

  if (sound_ReadTrackFromBuffer(pTrack, pBuffer, udwSize) == false)
    return nullptr;
  /* flag compressed audio load */
  if (pTrack->bCompressed == true)
    DebugTrace("sound_LoadTrackFromBuffer: {} is compressed!\n", pTrack->pName);
  return pTrack;
}

bool sound_LoadTrackFromFile(char szFileName[])
{
  /* allocate track */
  TRACK* pTrack = static_cast<TRACK*>(malloc(sizeof(TRACK)));

  if (pTrack != nullptr)
  {
    pTrack->bMemBuffer = false;
    pTrack->pName = static_cast<char*>(malloc(strlen(szFileName)+1));
    if (pTrack->pName == nullptr)
    {
      Fatal("sound_LoadTrackFromFile: Out of memory");
      return false;
    }
    strcpy(pTrack->pName, szFileName);
    pTrack->resID = HashStringIgnoreCase(szFileName);

    if (sound_ReadTrackFromFile(pTrack, szFileName) == false)
      return false;

    return sound_AddTrack(pTrack);
  }

  return false;
}

bool sound_ReleaseTrack(const TRACK* psTrack)
{
  if (psTrack->pName != nullptr)
    free(psTrack->pName);

  for (int32_t iTrack = 0; iTrack < g_iCurTracks; iTrack++)
    if (g_apTrack[iTrack] == psTrack)
      g_apTrack[iTrack] = nullptr;

  sound_FreeTrack(psTrack);

  return true;
}

void sound_CheckAllUnloaded(void)
{
  for (int32_t iTrack = 0; iTrack < MAX_TRACKS; iTrack++)
    ASSERT_TEXT(g_apTrack[iTrack] == NULL, "sound_CheckAllUnloaded: check audio.json for duplicate IDs\n");
}

bool sound_TrackLooped(int32_t iTrack)
{
  sound_CheckTrack(iTrack);

  return g_apTrack[iTrack]->bLoop;
}

int32_t sound_TrackAudibleRadius(int32_t iTrack)
{
  sound_CheckTrack(iTrack);

  return g_apTrack[iTrack]->iAudibleRadius;
}

int32_t sound_GetNumPlaying(int32_t iTrack)
{
  sound_CheckTrack(iTrack);

  return g_apTrack[iTrack]->iNumPlaying;
}

void sound_CheckSample(AUDIO_SAMPLE* psSample)
{
  ASSERT_TEXT(psSample->iSample >=0 || psSample->iSample == SAMPLE_NOT_ALLOCATED, "sound_CheckSample: sample %i out of range\n", psSample->iSample);
}

bool sound_CheckTrack(int32_t iTrack)
{
  if (iTrack < 0 || iTrack > g_iCurTracks - 1)
  {
    DebugTrace("sound_CheckTrack: track number {} outside max {}\n", iTrack, g_iCurTracks);
    return false;
  }

  if (g_apTrack[iTrack] == nullptr)
  {
    DebugTrace("sound_CheckTrack: track {} NULL\n", iTrack);
    return false;
  }

  return true;
}

int32_t sound_GetTrackTime(int32_t iTrack)
{
  sound_CheckTrack(iTrack);

  return g_apTrack[iTrack]->iTime;
}

int32_t sound_GetTrackPriority(int32_t iTrack)
{
  sound_CheckTrack(iTrack);

  return g_apTrack[iTrack]->iPriority;
}

int32_t sound_GetTrackVolume(int32_t iTrack)
{
  sound_CheckTrack(iTrack);

  return g_apTrack[iTrack]->iVol;
}

int32_t sound_GetTrackAudibleRadius(int32_t iTrack)
{
  sound_CheckTrack(iTrack);

  return g_apTrack[iTrack]->iAudibleRadius;
}

char* sound_GetTrackName(int32_t iTrack)
{
  ASSERT_TEXT(g_apTrack[iTrack] != NULL, "sound_GetTrackName: unallocated track");
  return g_apTrack[iTrack]->pName;
}

uint32_t sound_GetTrackHashName(int32_t iTrack)
{
  ASSERT_TEXT(g_apTrack[iTrack] != NULL, "sound_GetTrackName: unallocated track");
  return g_apTrack[iTrack]->resID;
}

bool sound_Play2DTrack(AUDIO_SAMPLE* psSample, bool bQueued)
{
  TRACK* psTrack = g_apTrack[psSample->iTrack];

  /* check only playing compressed audio on queue channel */
  if (psTrack->bCompressed)
  {
    DebugTrace("sound_PlayTrack: trying to play compressed speech {}!\n", psTrack->pName);
    return false;
  }

  return sound_Play2DSample(psTrack, psSample, bQueued);
}

bool sound_Play3DTrack(AUDIO_SAMPLE* psSample)
{
  TRACK* psTrack = g_apTrack[psSample->iTrack];

  if (psTrack->bCompressed)
  {
    DebugTrace("sound_PlayTrack: trying to play compressed audio {}!\n", psTrack->pName);
    return false;
  }

  return sound_Play3DSample(psTrack, psSample);
}

void sound_StopTrack(AUDIO_SAMPLE* psSample)
{
  sound_CheckSample(psSample);

  if (psSample->iSample != SAMPLE_NOT_ALLOCATED)
    sound_StopSample(psSample->iSample);

  /* do stopped callback */
  if (g_pStopTrackCallback != nullptr && psSample->psObj != nullptr)
    (g_pStopTrackCallback)(psSample);

  /* update number of samples playing */
  g_iSamples--;
}

void sound_PauseTrack(AUDIO_SAMPLE* psSample)
{
  if (psSample->iSample != SAMPLE_NOT_ALLOCATED)
    sound_StopSample(psSample->iSample);
}

void sound_FinishedCallback(AUDIO_SAMPLE* psSample)
{
  sound_CheckSample(psSample);

  if (g_apTrack[psSample->iTrack] != nullptr)
    g_apTrack[psSample->iTrack]->iTimeLastFinished = sound_GetGameTime();

  /* call user callback if specified */
  if (psSample->pCallback != nullptr)
    (psSample->pCallback)(psSample);

  /* set remove flag */
  psSample->bRemove = true;
}

int32_t sound_GetTrackID(TRACK* psTrack)
{
  int32_t i = 0;

  /* find matching track */
  for (i = 0; i < MAX_TRACKS; i++)
    if ((g_apTrack[i] != nullptr) && (g_apTrack[i] == psTrack))
      break;

  /* if matching track found return it else find empty track */
  if (i < MAX_TRACKS)
    return i;
  return SAMPLE_NOT_FOUND;
}

int32_t sound_GetAvailableID(void)
{
  int32_t i;

  for (i = 0; i < MAX_TRACKS; i++)
    if (g_apTrack[i] == nullptr)
      break;

  ASSERT_TEXT(i<MAX_TRACKS, "sound_GetTrackID: unused track not found!\n");

  if (i < MAX_TRACKS)
    return i;
  return SAMPLE_NOT_ALLOCATED;
}

int32_t sound_GetGlobalVolume(void)
{
  int32_t iVol;
  int32_t iGlobVol = AUDIO_VOL_MAX;

  if (g_bDevVolume == true)
  {
    MMRESULT mmRes = waveOutGetVolume(nullptr, (LPDWORD)&iVol);
    if (mmRes == MMSYSERR_NOERROR)
      iGlobVol = static_cast<int32_t>(LOWORD(iVol)) * AUDIO_VOL_MAX / 0xFFFF;
    else
      DebugTrace("sound_GetGlobalVolume: waveOutGetVolume failed\n");
  }

  return iGlobVol;
}

void sound_SetGlobalVolume(int32_t iVol)
{
  if (g_bDevVolume == true)
  {
    int32_t iWinVol = iVol * 0xFFFF / AUDIO_VOL_MAX;
    int32_t iNewVol = (iWinVol << 16) | iWinVol;

    MMRESULT mmRes = waveOutSetVolume(nullptr, iNewVol);
    if (mmRes != MMSYSERR_NOERROR)
      DebugTrace("sound_GetGlobalVolume: waveOutSetVolume failed\n");
  }
}

void sound_SetStoppedCallback(AUDIO_CALLBACK pStopTrackCallback) { g_pStopTrackCallback = pStopTrackCallback; }

uint32_t sound_GetTrackTimeLastFinished(int32_t iTrack)
{
  sound_CheckTrack(iTrack);

  return g_apTrack[iTrack]->iTimeLastFinished;
}

void sound_SetTrackTimeLastFinished(int32_t iTrack, uint32_t iTime)
{
  sound_CheckTrack(iTrack);

  g_apTrack[iTrack]->iTimeLastFinished = iTime;
}
