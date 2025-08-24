#include "pch.h"
#include "CDSpan.h"
#include "audio.h"
#include "DisplayDef.h"
#include "HCI.h"
#include "intdisplay.h"
#include "pieDef.h"

// turn on/off checks
#define	DONTTEST

// labels 
#define	LABEL1	"Wz2100"
#define	LABEL2	"Wz2100b"

// Declarations for the positioning of the box */
#define	CDSPAN_BOX_WIDTH		(300)
#define	CDSPAN_BOX_DEPTH		(60)
#define	CDLEFT					(D_W + (CDSPAN_BOX_WIDTH/2))
#define CDRIGHT					(DISP_WIDTH() - D_W - (CDSPAN_BOX_WIDTH/2))
#define TOP						((DISP_HEIGHT - CDSPAN_BOX_DEPTH)/2)
#define BOTTOM					((DISP_HEIGHT + CDSPAN_BOX_DEPTH)/2)

#define	MAX_VOL_NAMES			5

// -----------------------------------------------------------------------
// Static variables
/* Which CD is required */
static CD_INDEX g_CDrequired = DISC_INVALID;

/* CD validated callbacks */
static CDSPAN_CALLBACK g_fpOKCallback = nullptr;
static CDSPAN_CALLBACK g_fpCancelCallback = nullptr;

static BOOL g_bBoxVisible = FALSE;
static W_SCREEN* g_psCurWScreen = nullptr;

static STRING g_szCurDriveName[MAX_STR] = "";

// -----------------------------------------------------------------------
// Functions.
// -----------------------------------------------------------------------

BOOL cdspan_GetDriveName(BOOL bCheckAny, STRING szDriveName[], ...)
{
  UINT uiRet;
  STRING szDrives[MAX_STR], szVolNameList[MAX_VOL_NAMES][MAX_STR], seps[] = " ,\t\n",* token = nullptr;
  SDWORD i, j, iLabels;
  BOOL bFound = FALSE;
  va_list vArgList;
  char szVolName[MAX_STR], szSysName[MAX_STR];
  DWORD dwVolSerialNum, dwFlags, dwMaxlen;

  /* get list of volume names */
  iLabels = -1;
  va_start(vArgList, szDriveName);
  do
  {
    iLabels++;
    strcpy(szVolNameList[iLabels], va_arg(vArgList, STRING *));
  }
  while (strcmp(szVolNameList[iLabels], "") != 0);
  va_end(vArgList);

  /* check no labels entered */
  if (bCheckAny == FALSE && iLabels == 0)
    return FALSE;

  /* check all drives for CDROMs with matching labels */
  if (GetLogicalDriveStringsA(MAX_STR, szDrives))
  {
    /* go through string and remove single NULLs */
    for (i = 0; i < MAX_STR; i++)
      if (szDrives[i] == '\0')
      {
        if (szDrives[i + 1] == '\0')
          break;
        szDrives[i] = '\t';
      }

    /* strtok it */
    token = strtok(szDrives, seps);
    while (token != nullptr && bFound == FALSE)
    {
      uiRet = GetDriveTypeA(token);
      if (uiRet == DRIVE_CDROM)
      {
        if (bCheckAny == TRUE)
        {
          strcpy(g_szCurDriveName, token);
          strcpy(szDriveName, token);
          return TRUE;
        }

        if (GetVolumeInformationA(token, szVolName, MAX_STR, &dwVolSerialNum, &dwMaxlen, &dwFlags, szSysName, MAX_STR))
          for (j = 0; j < iLabels; j++)
            if (_stricmp(szVolName, szVolNameList[j]) == 0)
            {
              bFound = TRUE;
              break;
            }
      }

      /* Get next token: */
      if (bFound == FALSE)
        token = strtok(nullptr, seps);
    }
  }

  if (bFound == TRUE)
  {
    strcpy(g_szCurDriveName, token);
    strcpy(szDriveName, token);
    return TRUE;
  }
  strcpy(szDriveName, "");
  return FALSE;
}

// -----------------------------------------------------------------------

BOOL cdspan_GetCDLetter(STRING szDriveName[], CD_INDEX index)
{
  switch (index)
  {
    case DISC_ONE:
    case DISC_TWO:
      return cdspan_GetDriveName(FALSE, szDriveName, cdspan_GetDiskLabel(index), "");
    case DISC_EITHER:
      return cdspan_GetDriveName(FALSE, szDriveName, cdspan_GetDiskLabel(DISC_ONE), cdspan_GetDiskLabel(DISC_TWO), "");
    case DISC_INVALID:
      return cdspan_GetDriveName(TRUE, szDriveName, "");
  }
  return FALSE;
}

// -----------------------------------------------------------------------

void cdspan_PlayInGameAudio(STRING szFileName[], SDWORD iVol)
{
  STRING szStream[MAX_STR];//	szDrive[MAX_STR] = "",
  BOOL bPlaying = FALSE;

  audio_StopAll();

  wsprintfA(szStream, "%s%s", g_szCurDriveName, szFileName);
  bPlaying = audio_PlayStream(szStream, iVol, nullptr);

  /* try playing from hard disk */
  if (bPlaying == FALSE)
  {
    wsprintfA(szStream, "audio\\%s", szFileName);
    bPlaying = audio_PlayStream(szStream, iVol, nullptr);
  }
}

// -----------------------------------------------------------------------

static BOOL cdspan_GetCDLabel(STRING* szLabel)
{
  char szVolName[MAX_STR], szSysName[MAX_STR];
  DWORD dwVolSerialNum, dwFlags, dwMaxlen;

  if (GetVolumeInformationA(g_szCurDriveName, szVolName, MAX_STR, &dwVolSerialNum, &dwMaxlen, &dwFlags, szSysName, MAX_STR))
  {
    strcpy(szLabel, szVolName);
    return TRUE;
  }
  strcpy(szLabel, "");
  return FALSE;

  return TRUE;
}

// -----------------------------------------------------------------------

static BOOL cdspan_CheckForCD(STRING szVolumeLabel[])
{
  STRING szVolName[MAX_STR];

  if (cdspan_GetCDLabel(szVolName) && _stricmp(szVolumeLabel, szVolName) == 0)
    return TRUE;
  return FALSE;

  return TRUE;
}

const STRING* cdspan_GetCDStrFromIndex(CD_INDEX index)
{
  if (index == DISC_ONE)
    return LABEL1;
  if (index == DISC_TWO)
    return LABEL2;
  DBPRINTF(("cdspan_GetCDStrFromIndex: invalid cd index\n"));
  return nullptr;
}

// -----------------------------------------------------------------------

CD_INDEX cdspan_GetCDIndexFromStr(STRING* pStr)
{
  if (_stricmp(pStr, LABEL1) == 0)
    return DISC_ONE;
  if (_stricmp(pStr, LABEL2) == 0)
    return DISC_TWO;
  DBPRINTF(("cdspan_GetCDIndexFromStr: invalid cd string\n"));
  return DISC_INVALID;
}

// -----------------------------------------------------------------------

UDWORD getCDRealNumberIndex(CD_INDEX index)
{
  if (index == DISC_ONE)
    return (1);
  if (index == DISC_TWO)
    return (2);
  return (100);
}

// -----------------------------------------------------------------------
/* 	Returns the other CD number - uses a UDWORD cos we need the number
	from 1 and not from 0 
*/
UDWORD getOtherCDRealNumberIndex(void) { return (1); }

// -----------------------------------------------------------------------
/*	Establishes whether the cd that's requested is valid - ie - have we 
	already	got it in the drive? 
*/
BOOL cdIsValid(CD_INDEX cdRequired) { return TRUE; }

// -----------------------------------------------------------------------
/*	Returns the cd index (using the typedef names) for the requested 
	campaign number 1,2,3 and NOT 0,1,2
*/
CD_INDEX getCDForCampaign(UDWORD camNumber) { return DISC_INVALID; }

// -----------------------------------------------------------------------

BOOL showChangeCDBox(W_SCREEN* psCurWScreen, CD_INDEX CDrequired, CDSPAN_CALLBACK fpOKCallback, CDSPAN_CALLBACK fpCancelCallback)
{
  return TRUE;
}

// -----------------------------------------------------------------------

void cdspan_RemoveChangeCDBox(void)
{
}

// -----------------------------------------------------------------------
/* cdspan_ProcessCDChange returns TRUE if event processed */
BOOL cdspan_ProcessCDChange(UDWORD iID) { return FALSE; }

// -----------------------------------------------------------------------
// determine which cd is in, then return TRUE if it's a warzone cd.

BOOL cdspan_initialCDcheck() { return TRUE; }

// -----------------------------------------------------------------------

BOOL cdspan_DontTest(void) { return TRUE; }

// -----------------------------------------------------------------------

const STRING* cdspan_GetDiskLabel(CD_INDEX cdIndex)
{
  switch (cdIndex)
  {
    case DISC_ONE:
      return LABEL1;

    case DISC_TWO:
      return LABEL2;

    default:
      return "";
  }
}

// -----------------------------------------------------------------------
