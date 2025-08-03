#include "pch.h"
#include "Frame.h"
//render library
#include "piedef.h"
#include "piestate.h"
//#include "pal.h"
#include "bitimage.h"
#include "pcx.h"

#ifdef _WIN32
#include "texture.h"
#include "warzoneConfig.h"
#endif
#include "tex.h"

#include "Data.h"
#include "Display3ddef.h"
#include "Feature.h"
#include "FrameResource.h"
#include "Init.h"
#include "Mechanics.h"
#include "Script.h"
#include "ScriptVals.h"
#include "Stats.h"
#include "Structure.h"
#include "Text.h"
#include "anim.h"
#include "audio.h"
#include "display3d.h"
#include "droid.h"
#include "function.h"
#include "game.h"
#include "message.h"
#include "parser.h"
#include "research.h"

#ifdef PSX
#include "Display3D_psx.h"	
#include "locale.h"
#else
#include "multiplay.h"
#include "netplay.h"
#endif

/**********************************************************
 *
 * Local Variables
 *
 *********************************************************/

BOOL bTilesPCXLoaded = FALSE;

// whether a save game is currently being loaded
BOOL saveFlag = FALSE;
extern STRING aCurrResDir[255];		// Arse

#ifdef _WIN32
UDWORD cheatHash[CHEAT_MAXCHEAT];
#endif

/**********************************************************
 *
 * Source
 *
 *********************************************************/
#ifdef _WIN32

void calcCheatHash(UBYTE* pBuffer, const UDWORD size, const UDWORD cheat)
{
  if (!bMultiPlayer)
    return;

  // create the hash for that data block.
  cheatHash[cheat] = cheatHash[cheat] ^ NEThashBuffer(pBuffer, size);
}

void resetCheatHash()
{
  for (UDWORD i = 0; i < CHEAT_MAXCHEAT; i++)
    cheatHash[i] = 0;
}
#endif

/**********************************************************/

void dataSetSaveFlag(void) { saveFlag = TRUE; }
void dataClearSaveFlag(void) { saveFlag = FALSE; }

/* Load the body stats */
BOOL bufferSBODYLoad(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
#ifdef _WIN32
  calcCheatHash(pBuffer, size,CHEAT_SBODY);
#endif
  if (!loadBodyStats((SBYTE*)pBuffer, size))
    return FALSE;

  if (!allocComponentList(COMP_BODY, numBodyStats))
    return FALSE;

  // set a dummy value so the release function gets called
  *ppData = (void*)1;
  return TRUE;
}

void dataReleaseStats([[maybe_unused]] void* pData)
{
  freeComponentLists();
  statsShutDown();
}

/* Load the weapon stats */
BOOL bufferSWEAPONLoad(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
#ifdef _WIN32
  calcCheatHash(pBuffer, size, CHEAT_SWEAPON);
#endif
  if (!loadWeaponStats((SBYTE*)pBuffer, size))
    return FALSE;

  if (!allocComponentList(COMP_WEAPON, numWeaponStats))
    return FALSE;

  //not interested in this value
  *ppData = NULL;
  return TRUE;
}

/* Load the constructor stats */
BOOL bufferSCONSTRLoad(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
#ifdef _WIN32
  calcCheatHash(pBuffer, size,CHEAT_SCONSTR);
#endif
  if (!loadConstructStats((SBYTE*)pBuffer, size))
    return FALSE;

  if (!allocComponentList(COMP_CONSTRUCT, numConstructStats))
    return FALSE;

  //not interested in this value
  *ppData = NULL;
  return TRUE;
}

/* Load the ECM stats */
BOOL bufferSECMLoad(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
#ifdef _WIN32
  calcCheatHash(pBuffer, size,CHEAT_SECM);
#endif

  if (!loadECMStats((SBYTE*)pBuffer, size))
    return FALSE;

  if (!allocComponentList(COMP_ECM, numECMStats))
    return FALSE;

  //not interested in this value
  *ppData = NULL;
  return TRUE;
}

/* Load the Propulsion stats */
BOOL bufferSPROPLoad(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
#ifdef _WIN32
  calcCheatHash(pBuffer, size,CHEAT_SPROP);
#endif

  if (!loadPropulsionStats((SBYTE*)pBuffer, size))
    return FALSE;

  if (!allocComponentList(COMP_PROPULSION, numPropulsionStats))
    return FALSE;

  //not interested in this value
  *ppData = NULL;
  return TRUE;
}

/* Load the Sensor stats */
BOOL bufferSSENSORLoad(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
#ifdef _WIN32
  calcCheatHash(pBuffer, size,CHEAT_SSENSOR);
#endif

  if (!loadSensorStats((SBYTE*)pBuffer, size))
    return FALSE;

  if (!allocComponentList(COMP_SENSOR, numSensorStats))
    return FALSE;

  //not interested in this value
  *ppData = NULL;
  return TRUE;
}

/* Load the Repair stats */
BOOL bufferSREPAIRLoad(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
#ifdef _WIN32
  calcCheatHash(pBuffer, size,CHEAT_SREPAIR);
#endif

  if (!loadRepairStats((SBYTE*)pBuffer, size))
    return FALSE;

  if (!allocComponentList(COMP_REPAIRUNIT, numRepairStats))
    return FALSE;

  //not interested in this value
  *ppData = NULL;
  return TRUE;
}

/* Load the Brain stats */
BOOL bufferSBRAINLoad(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
#ifdef _WIN32
  calcCheatHash(pBuffer, size,CHEAT_SBRAIN);
#endif

  if (!loadBrainStats((SBYTE*)pBuffer, size))
    return FALSE;

  if (!allocComponentList(COMP_BRAIN, numBrainStats))
    return FALSE;

  //not interested in this value
  *ppData = NULL;
  return TRUE;
}

/* Load the Program stats */
/*BOOL bufferSPROGRAMLoad(UBYTE *pBuffer, UDWORD size, void **ppData)
{
	if (!loadProgramStats((SBYTE*)pBuffer, size))
	{
		return FALSE;
	}

	if (!allocComponentList(COMP_PROGRAM, numProgramStats))
	{
		return FALSE;
	}

	//not interested in this value
	*ppData = NULL;
	return TRUE;
}*/

/* Load the PropulsionType stats */
BOOL bufferSPROPTYPESLoad(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
#ifdef _WIN32
  calcCheatHash(pBuffer, size,CHEAT_SPROPTY);
#endif

  if (!loadPropulsionTypes((SBYTE*)pBuffer, size))
    return FALSE;

  //not interested in this value
  *ppData = NULL;
  return TRUE;
}

/* Load the propulsion type sound stats */
BOOL bufferSPROPSNDLoad(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
  if (!loadPropulsionSounds((SBYTE*)pBuffer, size))
    return FALSE;

  //not interested in this value
  *ppData = NULL;
  return TRUE;
}

/* Load the SSPECABIL stats */
BOOL bufferSSPECABILLoad(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
  if (!loadSpecialAbility((SBYTE*)pBuffer, size))
    return FALSE;

  //not interested in this value
  *ppData = NULL;
  return TRUE;
}

/* Load the STERRTABLE stats */
BOOL bufferSTERRTABLELoad(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
#ifdef _WIN32
  calcCheatHash(pBuffer, size,CHEAT_STERRT);
#endif

  if (!loadTerrainTable((SBYTE*)pBuffer, size))
    return FALSE;

  //not interested in this value
  *ppData = NULL;
  return TRUE;
}

/* Load the body/propulsion IMDs stats */
BOOL bufferSBPIMDLoad(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
  if (!loadBodyPropulsionIMDs((SBYTE*)pBuffer, size))
    return FALSE;

  //not interested in this value
  *ppData = NULL;
  return TRUE;
}

/* Load the weapon sound stats */
BOOL bufferSWEAPSNDLoad(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
  if (!loadWeaponSounds((SBYTE*)pBuffer, size))
    return FALSE;

  //not interested in this value
  *ppData = NULL;
  return TRUE;
}

/* Load the Weapon Effect modifier stats */
BOOL bufferSWEAPMODLoad(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
#ifdef _WIN32
  calcCheatHash(pBuffer, size,CHEAT_SWEAPMOD);
#endif

  if (!loadWeaponModifiers((SBYTE*)pBuffer, size))
    return FALSE;

  //not interested in this value
  *ppData = NULL;
  return TRUE;
}

/* Load the Template stats */
BOOL bufferSTEMPLLoad(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
#ifdef _WIN32
  calcCheatHash(pBuffer, size,CHEAT_STEMP);
#endif

  if (!loadDroidTemplates((SBYTE*)pBuffer, size))
    return FALSE;

  // set a dummy value so the release function gets called
  *ppData = (void*)1;
  return TRUE;
}

// release the templates
void dataSTEMPLRelease([[maybe_unused]] void* pData)
{
  //free the storage allocated to the droid templates
  droidTemplateShutDown();
}

/* Load the Template weapons stats */
BOOL bufferSTEMPWEAPLoad(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
#ifdef _WIN32
  calcCheatHash(pBuffer, size,CHEAT_STEMPWEAP);
#endif

  if (!loadDroidWeapons((SBYTE*)pBuffer, size))
    return FALSE;

  //not interested in this value
  *ppData = NULL;
  return TRUE;
}

/* Load the Template programs stats */
/*BOOL bufferSTEMPPROGLoad(UBYTE *pBuffer, UDWORD size, void **ppData)
{
	if (!loadDroidPrograms((SBYTE*)pBuffer, size))
	{
		return FALSE;
	}


	//not interested in this value
	*ppData = NULL;
	return TRUE;
}*/

/* Load the Structure stats */
BOOL bufferSSTRUCTLoad(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
#ifdef _WIN32
  calcCheatHash(pBuffer, size,CHEAT_SSTRUCT);
#endif

  if (!loadStructureStats((SBYTE*)pBuffer, size))
    return FALSE;

  if (!allocStructLists())
    return FALSE;

  // set a dummy value so the release function gets called
  *ppData = (void*)1;
  return TRUE;
}

// release the structure stats
void dataSSTRUCTRelease(const void* pData)
{
  UNUSEDPARAMETER(pData);

  freeStructureLists();
  structureStatsShutDown();
}

/* Load the Structure Weapons stats */
BOOL bufferSSTRWEAPLoad(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
#ifdef _WIN32
  calcCheatHash(pBuffer, size,CHEAT_SSTRWEAP);
#endif

  if (!loadStructureWeapons((SBYTE*)pBuffer, size))
    return FALSE;

  //not interested in this value
  *ppData = NULL;
  return TRUE;
}

/* Load the Structure Functions stats */
BOOL bufferSSTRFUNCLoad(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
#ifdef _WIN32
  calcCheatHash(pBuffer, size,CHEAT_STRFUNC);
#endif

  if (!loadStructureFunctions((SBYTE*)pBuffer, size))
    return FALSE;

  //not interested in this value
  *ppData = NULL;
  return TRUE;
}

/* Load the Structure strength modifier stats */
BOOL bufferSSTRMODLoad(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
#ifdef _WIN32
  calcCheatHash(pBuffer, size,CHEAT_SSTRMOD);
#endif

  if (!loadStructureStrengthModifiers((SBYTE*)pBuffer, size))
    return FALSE;

  //not interested in this value
  *ppData = NULL;
  return TRUE;
}

/* Load the Feature stats */
BOOL bufferSFEATLoad(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
#ifdef _WIN32
  calcCheatHash(pBuffer, size,CHEAT_SFEAT);
#endif

  if (!loadFeatureStats((SBYTE*)pBuffer, size))
    return FALSE;

  // set a dummy value so the release function gets called
  *ppData = (void*)1;
  return TRUE;
}

// free the feature stats
void dataSFEATRelease(const void* pData)
{
  UNUSEDPARAMETER(pData);

  featureStatsShutDown();
}

/* Load the Functions stats */
BOOL bufferSFUNCLoad(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
#ifdef _WIN32
  calcCheatHash(pBuffer, size,CHEAT_SFUNC);
#endif

  if (!loadFunctionStats((SBYTE*)pBuffer, size))
    return FALSE;

  //adjust max values of stats used in the design screen due to any possible upgrades
  adjustMaxDesignStats();

  // set a dummy value so the release function gets called
  *ppData = (void*)1;
  return TRUE;
}

// release the function stats
void dataSFUNCRelease(const void* pData)
{
  UNUSEDPARAMETER(pData);

  FunctionShutDown();
}

// release the research stats
void dataRESCHRelease(const void* pData)
{
  UNUSEDPARAMETER(pData);

  //free the storage allocated to the stats
  ResearchShutDown();
}

/* Load the Research stats */
BOOL bufferRESCHLoad(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
#ifdef _WIN32
  calcCheatHash(pBuffer, size,CHEAT_RESCH);
#endif

  //check to see if already loaded
  if (numResearch > 0)
  {
    //release previous data before loading in the new
    dataRESCHRelease(NULL);
  }

  if (!loadResearch((SBYTE*)pBuffer, size))
    return FALSE;

  /* set a dummy value so the release function gets called - the Release 
    function is now called when load up the next set
	//*ppData = (void *)1;
    pass back NULL so that can load the same name file for the next campaign*/
  *ppData = NULL;
  return TRUE;
}

/* Load the research pre-requisites */
BOOL bufferRPREREQLoad(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
#ifdef _WIN32
  calcCheatHash(pBuffer, size,CHEAT_RPREREQ);
#endif

  if (!loadResearchPR((SBYTE*)pBuffer, size))
    return FALSE;

  //not interested in this value
  *ppData = NULL;
  return TRUE;
}

/* Load the research components required */
/*BOOL bufferRCOMPREQLoad(UBYTE *pBuffer, UDWORD size, void **ppData)
{
	//DON'T DO ANYTHING WITH IT SINCE SHOULDN'T BE LOADING ANYMORE - AB 20/04/98
	if (!loadResearchArtefacts((SBYTE*)pBuffer, size, REQ_LIST))
	{
		return FALSE;
	}


	//not interested in this value
	*ppData = NULL;
	return TRUE;
}*/

/* Load the research components made redundant */
BOOL bufferRCOMPREDLoad(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
#ifdef _WIN32
  calcCheatHash(pBuffer, size,CHEAT_RCOMPRED);
#endif

  if (!loadResearchArtefacts((SBYTE*)pBuffer, size, RED_LIST))
    return FALSE;

  //not interested in this value
  *ppData = NULL;
  return TRUE;
}

/* Load the research component results */
BOOL bufferRCOMPRESLoad(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
#ifdef _WIN32
  calcCheatHash(pBuffer, size,CHEAT_RCOMPRES);
#endif

  if (!loadResearchArtefacts((SBYTE*)pBuffer, size, RES_LIST))
    return FALSE;

  //not interested in this value
  *ppData = NULL;
  return TRUE;
}

/* Load the research structures required */
BOOL bufferRSTRREQLoad(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
#ifdef _WIN32
  calcCheatHash(pBuffer, size,CHEAT_RSTRREQ);
#endif

  if (!loadResearchStructures((SBYTE*)pBuffer, size, REQ_LIST))
    return FALSE;

  //not interested in this value
  *ppData = NULL;
  return TRUE;
}

/* Load the research structures made redundant */
BOOL bufferRSTRREDLoad(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
#ifdef _WIN32
  calcCheatHash(pBuffer, size,CHEAT_RSTRRED);
#endif

  if (!loadResearchStructures((SBYTE*)pBuffer, size, RED_LIST))
    return FALSE;

  //not interested in this value
  *ppData = NULL;
  return TRUE;
}

/* Load the research structure results */
BOOL bufferRSTRRESLoad(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
#ifdef _WIN32
  calcCheatHash(pBuffer, size,CHEAT_RSTRRES);
#endif

  if (!loadResearchStructures((SBYTE*)pBuffer, size, RES_LIST))
    return FALSE;

  //not interested in this value
  *ppData = NULL;
  return TRUE;
}

/* Load the research functions */
BOOL bufferRFUNCLoad(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
#ifdef _WIN32
  calcCheatHash(pBuffer, size,CHEAT_RFUNC);
#endif

  if (!loadResearchFunctions((SBYTE*)pBuffer, size))
    return FALSE;

  //not interested in this value
  *ppData = NULL;
  return TRUE;
}

/* Load the message viewdata */
BOOL bufferSMSGLoad(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
  VIEWDATA* pViewData = loadViewData((SBYTE*)pBuffer, size);
  if (!pViewData)
    return FALSE;

  // set the pointer so the release function gets called with it
  *ppData = (void*)pViewData;
  return TRUE;
}

// release the message viewdata
void dataSMSGRelease(void* pData) { viewDataShutDown(pData); }

/* Load an imd */
BOOL dataIMDLoad(STRING* pFile, void** ppData)
{
  iIMDShape* psIMD = iV_IMDLoad(pFile,FALSE);
  if (psIMD == NULL)
  {
    DBERROR(("Please check that both file %s and it's texture file are present", pFile));
    return FALSE;
  }

  *ppData = psIMD;
  return TRUE;
}

/* Load an imd */
BOOL dataIMDBufferLoad(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
  iIMDShape* psIMD;

  UBYTE* pBufferPosition;

  pBufferPosition = pBuffer;

  BOOL BinaryPIE = TRUE;
  // Check for binary PIE files

  for (int Letter = 0; Letter < 4; Letter++)
  {
    char BinaryPieLetters[] = {"BPIE"};

    if (pBufferPosition[Letter] != BinaryPieLetters[Letter])	// if any on the letters are incorrect then it can't be a binary pie
    {
      BinaryPIE = FALSE;
      break;		// no point in continuing			
    }
  }

  if (BinaryPIE == FALSE)
  {
    psIMD = iV_ProcessIMD(&pBufferPosition, pBuffer + size, "", "",FALSE);
#ifndef FINALBUILD
    tpAddPIE(GetLastResourceFilename(), psIMD);
#endif
    if (psIMD == NULL)
    {
      DBERROR(("IMD load failed - %s", GetLastResourceFilename()));
      return FALSE;
    }
  }
  else
  {
    psIMD = iV_ProcessBPIE((iIMDShape*)(pBuffer + 4), size);
#ifndef FINALBUILD
    tpAddPIE(GetLastResourceFilename(), psIMD);
#endif
    if (psIMD == NULL)
    {
      DBERROR(("BinaryPIE load failed - %s",GetLastResourceFilename() ));
      return (FALSE);
    }
  }

  *ppData = psIMD;
  return TRUE;
}

BOOL dataIMGPAGELoad(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
  UNUSEDPARAMETER(size);

  iSprite* psSprite = MALLOC(sizeof(iSprite));
  if (!psSprite)
    return FALSE;

  if (!iV_PCXLoadMem((SBYTE*)pBuffer, psSprite,NULL))
  {
    DBERROR(("IMGPAGE load failed"));
    FREE(psSprite);
    return FALSE;
  }

  *ppData = psSprite;

  return TRUE;
}

void dataIMGPAGERelease(void* pData)
{
  iSprite* psSprite = pData;
  FREE(psSprite->bmp);
  FREE(psSprite);
}

// Tertiles loader. This version for software renderer.
BOOL dataTERTILESLoad(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
  if (pie_Hardware())
  {
    *ppData = NULL;
    return TRUE;
  }

  // tile loader.
  if (bTilesPCXLoaded)
  {
    DBPRINTF(("Reloading terrain tiles\n"));

    if (!pie_PCXLoadMemToBuffer((SBYTE*)pBuffer, &tilesPCX,NULL))
    {
      DBERROR(("TERTILES reload failed"));
      return FALSE;
    }
  }
  else
  {
    DBPRINTF(("Loading terrain tiles\n"));
    if (!iV_PCXLoadMem((SBYTE*)pBuffer, &tilesPCX,NULL))
    {
      DBERROR(("TERTILES load failed"));
      return FALSE;
    }
  }

  /* Squirt the tiles into a nice long thin bitmap */
  if (bTilesPCXLoaded)
  {
    if (!remakeTileTextures())
    {
      DBERROR(("Problem converting the terrain graphics file"));
      return (FALSE);
    }
  }
  else
  {
    if (!makeTileTextures())
    {
      DBERROR(("Problem converting the terrain graphics file"));
      return (FALSE);
    }
  }

  if (bTilesPCXLoaded)
    *ppData = NULL;
  else
  {
    bTilesPCXLoaded = TRUE;
    *ppData = &tilesPCX;
  }
  DBPRINTF(("Tiles loaded\n"));
  return TRUE;
}

void dataTERTILESRelease(void* pData)
{
  iSprite* psSprite = pData;

  freeTileTextures();
  FREE(psSprite->bmp);
  bTilesPCXLoaded = FALSE;
}

// Tertiles loader. This version for hardware renderer.
BOOL dataHWTERTILESLoad(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
  UNUSEDPARAMETER(size);

  if (!pie_Hardware())
  {
    *ppData = NULL;
    return TRUE;
  }

  // tile loader.
  if (bTilesPCXLoaded)
  {
    DBPRINTF(("Reloading terrain tiles\n"));

    if (!pie_PCXLoadMemToBuffer((SBYTE*)pBuffer, &tilesPCX,NULL))
    {
      DBERROR(("HWTERTILES reload failed"));
      return FALSE;
    }
  }
  else
  {
    DBPRINTF(("Loading terrain tiles\n"));
    if (!iV_PCXLoadMem((SBYTE*)pBuffer, &tilesPCX,NULL))
    {
      DBERROR(("HWTERTILES load failed"));
      return FALSE;
    }
  }

  if (pie_Hardware())
  {
    getTileRadarColours();
    // make several 256 * 256 pages
    if (bTilesPCXLoaded)
      remakeTileTexturePages(tilesPCX.width, tilesPCX.height,TILE_WIDTH, TILE_HEIGHT, tilesPCX.bmp);
    else
      makeTileTexturePages(tilesPCX.width, tilesPCX.height,TILE_WIDTH, TILE_HEIGHT, tilesPCX.bmp);
  }

  if (bTilesPCXLoaded)
    *ppData = NULL;
  else
  {
    bTilesPCXLoaded = TRUE;
    *ppData = &tilesPCX;
  }
  DBPRINTF(("HW Tiles loaded\n"));
  return TRUE;
}

void dataHWTERTILESRelease(void* pData)
{
  iSprite* psSprite = pData;

  freeTileTextures();
  FREE(psSprite->bmp);
  bTilesPCXLoaded = FALSE;
  pie_TexShutDown();
}

BOOL dataIMGLoad(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
  IMAGEFILE* ImageFile = iV_LoadImageFile(pBuffer, size);
  if (ImageFile == NULL)
    return FALSE;

  *ppData = ImageFile;

  return TRUE;
}

void dataIMGRelease(void* pData) { iV_FreeImageFile(pData); }

#define TEXTUREWIDTH (256)
#define TEXTUREHEIGHT (256)

/* Load a texturepage into memory */

BOOL bufferTexPageLoad(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
  STRING texfile[255];
  SDWORD i;
  //	BOOL		bFound = FALSE;
  size;	// why?

  // generate a texture page name in "page-xx" format
  strncpy(texfile, GetLastResourceFilename(), 254);
  texfile[254] = 0;
  resToLower(texfile);

  DBPRINTF(("%s texturepage ...\n",texfile));

  if (war_GetAdditive())//(war_GetTranslucent())
  {
    //hardware
    if (strstr(texfile, "soft") != NULL)//and this is a software textpage
    {
      //so dont load it
      *ppData = NULL;
      return TRUE;
    }
  }
  else
  {
    //software or old d3d card
    if (strstr(texfile, "hard") != NULL)//and this is a hardware textpage
    {
      //so dont load it
      *ppData = NULL;
      return TRUE;
    }
  }

  if (strncmp(texfile, "page-", 5) == 0)
  {
    for (i = 5; i < (SDWORD)strlen(texfile); i++)
    {
      if (!isdigit(texfile[i]))
        break;
    }
    texfile[i] = 0;
  }
  SetLastResourceFilename(texfile);
  SetLastResourceHash(texfile);

  DBPRINTF(("%s texturepage added (len=%d)\n",texfile,strlen(texfile)));

  // see if this texture page has already been loaded
  if (resPresent("TEXPAGE", texfile))
  {
    // replace the old texture page with the new one
    SDWORD id = pie_ReloadTexPage(texfile, pBuffer);
    ASSERT((id >=0,"pie_ReloadTexPage failed"));
    *ppData = NULL;
  }
  else
  {
    TEXTUREPAGE* NewTexturePage = MALLOC(sizeof(TEXTUREPAGE));
    if (!NewTexturePage)
      return FALSE;

    NewTexturePage->Texture = NULL;
    NewTexturePage->Palette = NULL;

    iPalette* psPal = MALLOC(sizeof(iPalette));
    if (!psPal)
      return FALSE;

    iSprite* psSprite = MALLOC(sizeof(iSprite));
    if (!psSprite)
      return FALSE;

    if (!iV_PCXLoadMem((SBYTE*)pBuffer, psSprite, NULL))
    {
      FREE(psSprite);
      return FALSE;
    }

    NewTexturePage->Texture = psSprite;
    NewTexturePage->Palette = psPal;

    //Hack mar8 to load	textures in order	
    /*	for(i=0;i<_TEX_INDEX;i++)
      {	
        if (_stricmp(texfile,_TEX_PAGE[i].name) != 0)
        {
          bFound = TRUE;
          break;
        }
      }
      if (!bFound) 
    */
    {
      pie_AddBMPtoTexPages(psSprite, texfile, 1, FALSE, TRUE);
    }
    //Hack end

    *ppData = NewTexturePage;
  }

  return TRUE;
}

BOOL bufferTexPageLoadSoftOnly(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
  if (!war_GetTranslucent())
    return bufferTexPageLoad(pBuffer, size, ppData);
  *ppData = NULL;
  return TRUE;
}

BOOL bufferTexPageLoadHardOnly(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
  if (war_GetTranslucent())
    return bufferTexPageLoad(pBuffer, size, ppData);
  *ppData = NULL;
  return TRUE;
}

/* Release an iSprite */
void dataISpriteRelease(void* pData)
{
  iSprite* psSprite = pData;

  FREE(psSprite->bmp);
  FREE(psSprite);
}

/* Release a texPage */
void dataTexPageRelease(void* pData)
{
#ifdef _WIN32

  TEXTUREPAGE* Tpage = pData;

  // We need to handle null texpage data 
  if (Tpage == NULL)
    return;

  if (Tpage->Texture != NULL)
  {
    if (Tpage->Texture->bmp != NULL)
    FREE(Tpage->Texture->bmp);
    FREE(Tpage->Texture);
  }
  if (Tpage->Palette != NULL)
  FREE(Tpage->Palette);

  FREE(pData);
#endif
}

#ifdef _WIN32

/* Load an audio file */
BOOL dataAudioLoad(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
  TRACK* psTrack;

  if (audio_Disabled() == TRUE)
  {
    *ppData = NULL;
    return TRUE;
  }
  if ((psTrack = audio_LoadTrackFromBuffer(pBuffer, size)) == NULL)
    return FALSE;

  /* save track data */
  *ppData = psTrack;

  return TRUE;
}

void dataAudioRelease(void* pData)
{
  if (audio_Disabled() == TRUE)
    UNUSEDPARAMETER(pData);
  else
  {
    TRACK* psTrack = pData;

    ASSERT((PTRVALID(psTrack, sizeof(TRACK)), "dataAudioRelease: invalid track pointer"));

    audio_ReleaseTrack(psTrack);
    FREE(psTrack);
  }
}

/* Load an audio file */
BOOL dataAudioCfgLoad(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
  *ppData = NULL;

  if (audio_Disabled() == FALSE && ParseResourceFile(pBuffer, size) == FALSE)
    return FALSE;
  return TRUE;
}
#endif

#ifdef _WIN32
/* Load an anim file */
BOOL dataAnimLoad(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
  BASEANIM* psAnim;

  size;

  if ((psAnim = anim_LoadFromBuffer(pBuffer, size)) == NULL)
    return FALSE;

  /* copy anim for return */
  *ppData = psAnim;

  return TRUE;
}

/* Load an audio config file */
BOOL dataAnimCfgLoad(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
  *ppData = NULL;

  if (ParseResourceFile(pBuffer, size) == FALSE)
    return FALSE;

  return TRUE;
}

#endif
void dataAnimRelease(void* pData) { anim_ReleaseAnim(pData); }

/* Load a string resource file */
BOOL dataStrResLoad(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
  // recreate the string resource if it was freed by a WRF release
  if (psStringRes == NULL)
  {
    if (!stringsInitialise())
      return FALSE;
  }

  if (!strresLoad(psStringRes, pBuffer, size))
    return FALSE;

  *ppData = psStringRes;
  return TRUE;
}

void dataStrResRelease(const void* pData)
{
  UNUSEDPARAMETER(pData);

  if (psStringRes != NULL)
  {
    strresDestroy(psStringRes);
    psStringRes = NULL;
  }
}

/* Load a script file */
// All scripts, binary or otherwise are now passed through this routine
BOOL dataScriptLoad(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
  SCRIPT_CODE* psProg = NULL;
  BLOCK_HEAP* psHeap;
  BOOL printHack = FALSE;

#ifdef _WIN32
  calcCheatHash(pBuffer, size,CHEAT_SCRIPT);
#endif

#ifndef NOSCRIPT
  DBPRINTF(("COMPILING SCRIPT ...%s\n",GetLastResourceFilename()));
  // make sure the memory system uses normal malloc for a compile
  psHeap = memGetBlockHeap();
  memSetBlockHeap(NULL);

  if (!scriptCompile(pBuffer, size, &psProg, SCRIPTTYPE))		// see script.h
  {
    DBERROR(("Script %s did not compile", GetLastResourceFilename()));
    return FALSE;
  }
  memSetBlockHeap(psHeap);

  if (printHack)
    cpPrintProgram(psProg);

  *ppData = psProg;
#endif
  return TRUE;
}

// Load a script variable values file
BOOL dataScriptLoadVals(UBYTE* pBuffer, const UDWORD size, void** ppData)
{
  *ppData = NULL;

  calcCheatHash(pBuffer, size,CHEAT_SCRIPTVAL);

  // don't load anything if a saved game is being loaded
  if (saveFlag)
    return TRUE;

  DBPRINTF(("Loading script data %s\n",GetLastResourceFilename()));

  if (!scrvLoad(pBuffer, size))
    return FALSE;

  *ppData = NULL;
  return TRUE;
}

BOOL dataSaveGameLoad(STRING* pFile, void** ppData)
{
  if (!stageTwoInitialise())
    return FALSE;

  if (!loadGameInit(pFile,TRUE))
    return FALSE;
  if (!loadGame(pFile, !KEEPOBJECTS, FREEMEM,TRUE))
    return FALSE;

  if (!newMapInitialise())
    return FALSE;

  //not interested in this value
  *ppData = NULL;
  return TRUE;
}

// New reduced resource type ... specially for PSX
// These are statically defined in data.c
// this is also defined in frameresource.c - needs moving to a .h file
typedef struct
{
  const char* aType;				// points to the string defining the type (e.g. SCRIPT) - NULL indicates end of list
  RES_BUFFERLOAD buffLoad;	// routine to process the data for this type 
  RES_FREE release;			// routine to release the data (NULL indicates none)
  void* ResourceData;			// Linked list of data - set to null initially
  UDWORD HashedType;			// hashed version of aType
} RES_TYPE_MIN;

static RES_TYPE_MIN ResourceTypes[] = {
  {"SWEAPON", bufferSWEAPONLoad, NULL},
  {"SBODY", bufferSBODYLoad, dataReleaseStats},
  {"SBRAIN", bufferSBRAINLoad, NULL},
  {"SPROP", bufferSPROPLoad, NULL},
  {"SSENSOR", bufferSSENSORLoad, NULL},
  {"SECM", bufferSECMLoad, NULL},
  {"SREPAIR", bufferSREPAIRLoad, NULL},
  {"SCONSTR", bufferSCONSTRLoad, NULL},
  {"SPROPTYPES", bufferSPROPTYPESLoad, NULL},
  {"SPROPSND", bufferSPROPSNDLoad, NULL},
  {"STERRTABLE", bufferSTERRTABLELoad, NULL},
  {"SSPECABIL", bufferSSPECABILLoad, NULL},
  {"SBPIMD", bufferSBPIMDLoad, NULL},
  {"SWEAPSND", bufferSWEAPSNDLoad, NULL},
  {"SWEAPMOD", bufferSWEAPMODLoad, NULL},
  {"STEMPL", bufferSTEMPLLoad, dataSTEMPLRelease},	//template and associated files
  {"STEMPWEAP", bufferSTEMPWEAPLoad, NULL},
  {"SSTRUCT", bufferSSTRUCTLoad, dataSSTRUCTRelease},		//structure stats and associated files
  {"SSTRFUNC", bufferSSTRFUNCLoad, NULL},
  {"SSTRWEAP", bufferSSTRWEAPLoad, NULL},
  {"SSTRMOD", bufferSSTRMODLoad, NULL},
  {"SFEAT", bufferSFEATLoad, dataSFEATRelease},	//feature stats file
  {"SFUNC", bufferSFUNCLoad, dataSFUNCRelease},	//function stats file
  {"RESCH", bufferRESCHLoad, dataRESCHRelease},	//research stats files
  {"RPREREQ", bufferRPREREQLoad, NULL},
  {"RCOMPRED", bufferRCOMPREDLoad, NULL},
  {"RCOMPRES", bufferRCOMPRESLoad, NULL},
  {"RSTRREQ", bufferRSTRREQLoad, NULL},
  {"RSTRRED", bufferRSTRREDLoad, NULL},
  {"RSTRRES", bufferRSTRRESLoad, NULL},
  {"RFUNC", bufferRFUNCLoad, NULL},
  {"SMSG", bufferSMSGLoad, dataSMSGRelease},
  {"SCRIPT", dataScriptLoad, (RES_FREE)scriptFreeCode},
  {"SCRIPTVAL", dataScriptLoadVals, NULL},
  {"STR_RES", dataStrResLoad, dataStrResRelease},
  {"IMGPAGE", dataIMGPAGELoad, dataIMGPAGERelease},
  {"TERTILES", dataTERTILESLoad, dataTERTILESRelease},
  {"HWTERTILES", dataHWTERTILESLoad, dataHWTERTILESRelease},
  {"AUDIOCFG", dataAudioCfgLoad, NULL},
  {"WAV", dataAudioLoad, dataAudioRelease},
  {"ANI", dataAnimLoad, dataAnimRelease},
  {"ANIMCFG", dataAnimCfgLoad, NULL},
  {"IMG", dataIMGLoad, dataIMGRelease},
  {"TEXPAGE", bufferTexPageLoad, dataTexPageRelease},
  {"IMD", dataIMDBufferLoad, (RES_FREE)iV_IMDRelease},
  {NULL,NULL,NULL}		// indicates end of list
};

/* Pass all the data loading functions to the framework library */
BOOL dataInitLoadFuncs(void)
{
  // init the cheat system;
  resetCheatHash();

  RES_TYPE_MIN* CurrentType = ResourceTypes;	// point to the first entry

  // While there are still some entries in the list
  while (1)
  {
    if (CurrentType->aType == NULL)
      break;		// if we are at end of list exit 

    if (!resAddBufferLoad(CurrentType->aType, CurrentType->buffLoad, CurrentType->release))
      return FALSE;	// error whilst adding a buffer load
    CurrentType++;
  }

  // Now add the only file load left!
  if (!resAddFileLoad("SAVEGAME", dataSaveGameLoad, NULL))
    return FALSE;

  return TRUE;
}
