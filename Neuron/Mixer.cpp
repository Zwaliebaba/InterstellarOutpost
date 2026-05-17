#include "pch.h"
#include "mixer.h"

static HMIXER g_hMixer;
static DWORD g_dwCDControlID, g_dwWavControlID, g_iVolRangeCD, g_iVolRangeWav, g_iWinVolWav, g_iWinVolCD, g_iInGameVolWav, g_iInGameVolCD;
static bool bMixerOK = false;

static bool mixer_GetVolumeControlID(DWORD dwComponentType, DWORD* pdwControlID, DWORD* piVolRange)
{
  MMRESULT mmRes;
  UINT i;
  MIXERLINE mixerLine;
  MIXERLINECONTROLS mixerLineControls;
  MIXERCONTROL* aMixerControl = nullptr;
  bool bControlFound = false;

  /* get mixer line */
  memset(&mixerLine, 0, sizeof(MIXERLINE));
  mixerLine.cbStruct = sizeof(MIXERLINE);
  mixerLine.dwComponentType = dwComponentType;
  if ((mmRes = mixerGetLineInfo((HMIXEROBJ)g_hMixer, &mixerLine, MIXER_GETLINEINFOF_COMPONENTTYPE)) != MMSYSERR_NOERROR)
  {
    DebugTrace("mixer_GetVolumeControlID: mixerGetLineInfo failed\n ");
    return false;
  }
  /* allocate control space */
  aMixerControl = static_cast<MIXERCONTROL*>(malloc(mixerLine.cControls * sizeof(MIXERCONTROL)));
  if (aMixerControl == nullptr)
  {
    DebugTrace("mixer_GetVolumeControlID: malloc failed\n ");
    return false;
  }

  /* get control details */
  memset(&mixerLineControls, 0, sizeof(MIXERLINECONTROLS));
  mixerLineControls.cbStruct = sizeof(MIXERLINECONTROLS);
  mixerLineControls.dwLineID = mixerLine.dwLineID;
  mixerLineControls.cControls = mixerLine.cControls;
  mixerLineControls.cbmxctrl = sizeof(MIXERCONTROL);
  mixerLineControls.pamxctrl = aMixerControl;
  if ((mmRes = mixerGetLineControls((HMIXEROBJ)g_hMixer, &mixerLineControls, MIXER_GETLINECONTROLSF_ALL)) != MMSYSERR_NOERROR)
  {
    DebugTrace("mixer_GetVolumeControlID: mixerGetLineControls failed\n ");
    return false;
  }
  /* find volume channel */
  for (i = 0; i < mixerLine.cControls; i++)
    if (aMixerControl[i].dwControlType == MIXERCONTROL_CONTROLTYPE_VOLUME)
    {
      *pdwControlID = aMixerControl[i].dwControlID;
      bControlFound = true;
      break;
    }

  /* save control volume range */
  if (bControlFound == true)
    *piVolRange = aMixerControl[i].Bounds.dwMaximum - aMixerControl[i].Bounds.dwMinimum;

  free(aMixerControl);

  return bControlFound;
}

void mixer_SaveWinVols()
{
  g_iWinVolWav = mixer_GetWavVolume();
  g_iWinVolCD = mixer_GetCDVolume();
}

void mixer_RestoreWinVols()
{
  /* restore Windows volumes */
  mixer_SetWavVolume(g_iWinVolWav);
  mixer_SetCDVolume(g_iWinVolCD);
}

void mixer_SaveIngameVols()
{
  g_iInGameVolWav = mixer_GetWavVolume();
  g_iInGameVolCD = mixer_GetCDVolume();
}

void mixer_RestoreIngameVols()
{
  mixer_SetWavVolume(g_iInGameVolWav);
  mixer_SetCDVolume(g_iInGameVolCD);
}

bool mixer_Open(void)
{
  MIXERCAPS mixerCaps;
  MMRESULT mmRes;

  if ((mmRes = mixerGetDevCaps(0, &mixerCaps, sizeof(MIXERCAPS))) != MMSYSERR_NOERROR)
  {
    DebugTrace("mixer_Open: mixerGetDevCaps failed\n ");
    return false;
  }

  /* open mixer */
  if ((mmRes = mixerOpen(&g_hMixer, 0, 0, 0, MIXER_OBJECTF_MIXER)) != MMSYSERR_NOERROR)
  {
    DebugTrace("mixer_Open: mixerOpen failed\n ");
    return false;
  }

  /* get CD and wav volume controls */
  bMixerOK = mixer_GetVolumeControlID(MIXERLINE_COMPONENTTYPE_SRC_COMPACTDISC, &g_dwCDControlID, &g_iVolRangeCD);
  if (bMixerOK == true)
    bMixerOK = mixer_GetVolumeControlID(MIXERLINE_COMPONENTTYPE_SRC_WAVEOUT, &g_dwWavControlID, &g_iVolRangeWav);

  /* check volume controls found */
  if (bMixerOK == false)
  {
    DebugTrace("mixer_Open: couldn't get mixer controls\n ");
    mixerClose(g_hMixer);
    return false;
  }

  mixer_SaveWinVols();

  return true;
}

void mixer_Close(void)
{
  mixer_RestoreWinVols();

  if (bMixerOK == true)
    mixerClose(g_hMixer);
}

static int32_t mixer_GetVolume(DWORD dwControlID, DWORD iVolRange)
{
  int32_t iVol = 0;
  MMRESULT mmRes;
  MIXERCONTROLDETAILS mixerCntlDetails;
  MIXERCONTROLDETAILS_UNSIGNED mxCntrlDetUnSigned;

  if (bMixerOK == true)
  {
    memset(&mixerCntlDetails, 0, sizeof(MIXERCONTROLDETAILS));
    mixerCntlDetails.cbStruct = sizeof(MIXERCONTROLDETAILS);
    mixerCntlDetails.dwControlID = dwControlID;
    mixerCntlDetails.cChannels = 1;
    mixerCntlDetails.cbDetails = sizeof(MIXERCONTROLDETAILS_UNSIGNED);
    mixerCntlDetails.paDetails = &mxCntrlDetUnSigned;
    if ((mmRes = mixerGetControlDetails((HMIXEROBJ)g_hMixer, &mixerCntlDetails, MIXER_GETCONTROLDETAILSF_VALUE)) != MMSYSERR_NOERROR)
      return 0;

    /* scale audio 0->AUDIO_VOL_MAX-1 */
    iVol = mxCntrlDetUnSigned.dwValue * AUDIO_VOL_MAX / iVolRange;
  }

  return iVol;
}

static void mixer_SetVolume(DWORD dwControlID, DWORD iVolRange, int32_t iVol)
{
  MMRESULT mmRes;
  MIXERCONTROLDETAILS mixerCntlDetails;
  MIXERCONTROLDETAILS_UNSIGNED mxCntrlDetUnSigned;

  if (bMixerOK == true)
  {
    ASSERT_TEXT(iVol>=0 && iVol<=AUDIO_VOL_MAX, "mixer_SetVolume: vol %i out of range 0->100", iVol );

    /* scale audio 0->AUDIO_VOL_MAX-1 */
    mxCntrlDetUnSigned.dwValue = iVol * iVolRange / AUDIO_VOL_MAX;

    memset(&mixerCntlDetails, 0, sizeof(MIXERCONTROLDETAILS));
    mixerCntlDetails.cbStruct = sizeof(MIXERCONTROLDETAILS);
    mixerCntlDetails.dwControlID = dwControlID;
    mixerCntlDetails.cChannels = 1;
    mixerCntlDetails.cbDetails = sizeof(MIXERCONTROLDETAILS_UNSIGNED);
    mixerCntlDetails.paDetails = &mxCntrlDetUnSigned;
    if ((mmRes = mixerSetControlDetails((HMIXEROBJ)g_hMixer, &mixerCntlDetails, MIXER_GETCONTROLDETAILSF_VALUE)) != MMSYSERR_NOERROR)
      return;
  }
}

int32_t mixer_GetCDVolume(void)
{
  return mixer_GetVolume(g_dwCDControlID, g_iVolRangeCD);
}

void mixer_SetCDVolume(int32_t iVol)
{
  mixer_SetVolume(g_dwCDControlID, g_iVolRangeCD, iVol);
}

int32_t mixer_GetWavVolume(void)
{
  return mixer_GetVolume(g_dwWavControlID, g_iVolRangeWav);
}

void mixer_SetWavVolume(int32_t iVol)
{
  mixer_SetVolume(g_dwWavControlID, g_iVolRangeWav, iVol);
}
