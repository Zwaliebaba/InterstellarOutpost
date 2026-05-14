#include "pch.h"
#include "Data.h"
#include "anim.h"
#include "LegacyAudio.h"
#include "BitImage.h"
#include "Display3D.h"
#include "Display3Ddef.h"
#include "Droid.h"
#include "dx6TexMan.h"
#include "Feature.h"
#include "FrameResource.h"
#include "function.h"
#include "game.h"
#include "imdLoad.h"
#include "Init.h"
#include "Mechanics.h"
#include "Message.h"
#include "multiplay.h"
#include "NetPlayStub.h"
#include "parser.h"
#include "pcx.h"
#include "piedef.h"
#include "Research.h"
#include "Renderer.h"
#include "DX9Backend.h"
#include "Script.h"
#include "ScriptVals.h"
#include "Stats.h"
#include "Structure.h"
#include "tex.h"
#include "Text.h"
#include "Texture.h"
#include "warzoneConfig.h"
#include "DDSTextureLoader.h"

#ifndef RELEASE
#define RELEASE(x) if ((x) != nullptr) { (x)->Release(); (x) = nullptr; }
#endif

static BOOL dataIsDDS(const char* pBuffer, UDWORD size)
{
  if (size < 4)
    return FALSE;

  return memcmp(pBuffer, "DDS ", 4) == 0;
}

static BOOL dataCreateDDSTexturePage(const char* pBuffer, UDWORD size, TEXTUREPAGE* NewTexturePage, const char* texfile)
{
  auto backend = Renderer::GetDX9Backend();
  if (backend == nullptr)
  {
    Fatal("bufferTexPageLoad: DX9 backend not available for DDS texture page {}", texfile);
    return FALSE;
  }

  IDirect3DTexture9* pTexture = nullptr;
  HRESULT hr = DirectX::CreateDDSTextureFromMemory(backend->GetDevice(), reinterpret_cast<const uint8_t*>(pBuffer), size, &pTexture);
  if (FAILED(hr) || pTexture == nullptr)
  {
    DebugTrace("bufferTexPageLoad: failed to load DDS texture page '{}' (0x{:x})\n", texfile, hr);
    return FALSE;
  }

  D3DSURFACE_DESC surfaceDesc = {};
  hr = pTexture->GetLevelDesc(0, &surfaceDesc);
  if (FAILED(hr))
  {
    RELEASE(pTexture);
    DebugTrace("bufferTexPageLoad: failed to inspect DDS texture page '{}' (0x{:x})\n", texfile, hr);
    return FALSE;
  }

  NewTexturePage->Texture = static_cast<iSprite*>(MALLOC(sizeof(iSprite)));
  if (NewTexturePage->Texture == nullptr)
  {
    RELEASE(pTexture);
    return FALSE;
  }

  NewTexturePage->Texture->bmp = nullptr;
  NewTexturePage->Texture->width = surfaceDesc.Width;
  NewTexturePage->Texture->height = surfaceDesc.Height;
  NewTexturePage->NativeTexture = pTexture;

  if (pie_AddNativeTextureToTexPages(pTexture, surfaceDesc.Width, surfaceDesc.Height, texfile, iV_TEX_TYPE_DDS, TRUE) < 0)
  {
    FREE(NewTexturePage->Texture);
    NewTexturePage->Texture = nullptr;
    RELEASE(pTexture);
    NewTexturePage->NativeTexture = nullptr;
    return FALSE;
  }

  DebugTrace("bufferTexPageLoad: loaded DDS texture page '{}' ({}x{})\n", texfile, surfaceDesc.Width, surfaceDesc.Height);
  return TRUE;
}

static BOOL dataReloadDDSTexturePage(const char* pBuffer, UDWORD size, const char* texfile)
{
  auto Tpage = static_cast<TEXTUREPAGE*>(resGetData("TEXPAGE", texfile));
  if (Tpage == nullptr)
    return FALSE;

  auto backend = Renderer::GetDX9Backend();
  if (backend == nullptr)
  {
    Fatal("bufferTexPageLoad: DX9 backend not available for DDS reload {}", texfile);
    return FALSE;
  }

  IDirect3DTexture9* pTexture = nullptr;
  HRESULT hr = DirectX::CreateDDSTextureFromMemory(backend->GetDevice(), reinterpret_cast<const uint8_t*>(pBuffer), size, &pTexture);
  if (FAILED(hr) || pTexture == nullptr)
  {
    DebugTrace("bufferTexPageLoad: failed to reload DDS texture page '{}' (0x{:x})\n", texfile, hr);
    return FALSE;
  }

  D3DSURFACE_DESC surfaceDesc = {};
  hr = pTexture->GetLevelDesc(0, &surfaceDesc);
  if (FAILED(hr))
  {
    RELEASE(pTexture);
    return FALSE;
  }

  if (Tpage->Texture == nullptr)
  {
    Tpage->Texture = static_cast<iSprite*>(MALLOC(sizeof(iSprite)));
    if (Tpage->Texture == nullptr)
    {
      RELEASE(pTexture);
      return FALSE;
    }
    Tpage->Texture->bmp = nullptr;
  }

  Tpage->Texture->width = surfaceDesc.Width;
  Tpage->Texture->height = surfaceDesc.Height;

  RELEASE(Tpage->NativeTexture);
  Tpage->NativeTexture = pTexture;

  for (SDWORD i = 0; i < _TEX_INDEX; i++)
  {
    if (_stricmp(texfile, _TEX_PAGE[i].name) == 0)
    {
      _TEX_PAGE[i].source = TEXPAGE_SOURCE_DDS;
      _TEX_PAGE[i].pNativeTexture = pTexture;
      _TEX_PAGE[i].tex.bmp = nullptr;
      _TEX_PAGE[i].tex.width = surfaceDesc.Width;
      _TEX_PAGE[i].tex.height = surfaceDesc.Height;
      _TEX_PAGE[i].tex.xshift = 0;
      dtm_SetNativeTexturePage(i, pTexture, surfaceDesc.Width, surfaceDesc.Height);
      DebugTrace("bufferTexPageLoad: reloaded DDS texture page '{}' (slot {}, {}x{})\n", texfile, i, surfaceDesc.Width, surfaceDesc.Height);
      return TRUE;
    }
  }

  RELEASE(pTexture);
  return FALSE;
}

static BOOL bTilesPCXLoaded = FALSE;

// whether a save game is currently being loaded
static BOOL saveFlag = FALSE;
extern char aCurrResDir[255]; // Arse

UDWORD cheatHash[CHEAT_MAXCHEAT];

static void calcCheatHash(const char* pBuffer, UDWORD size, UDWORD cheat)
{
  if (!bMultiPlayer)
    return;

  // create the hash for that data block.
  cheatHash[cheat] = cheatHash[cheat] ^ NEThashBuffer((uint8_t*)pBuffer, size);
}

void resetCheatHash()
{
  for (UDWORD i = 0; i < CHEAT_MAXCHEAT; i++)
    cheatHash[i] = 0;
}

void dataSetSaveFlag(void) { saveFlag = TRUE; }
void dataClearSaveFlag(void) { saveFlag = FALSE; }

/* Load the body stats */
static BOOL bufferSBODYLoad(const char* pBuffer, UDWORD size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_SBODY);
  if (!loadBodyStats(pBuffer, size))
    return FALSE;

  if (!allocComponentList(COMP_BODY, numBodyStats))
    return FALSE;

  // set a dummy value so the release function gets called
  *ppData = reinterpret_cast<void*>(static_cast<uintptr_t>(1));
  return TRUE;
}

static void dataReleaseStats(const void* pData)
{
  UNUSEDPARAMETER(pData);

  freeComponentLists();
  statsShutDown();
}

/* Load the weapon stats */
static BOOL bufferSWEAPONLoad(const char* pBuffer, UDWORD size, void** ppData)
{
  calcCheatHash(pBuffer, size, CHEAT_SWEAPON);
  if (!loadWeaponStats(pBuffer, size))
    return FALSE;

  if (!allocComponentList(COMP_WEAPON, numWeaponStats))
    return FALSE;

  //not interested in this value
  *ppData = nullptr;
  return TRUE;
}

/* Load the constructor stats */
static BOOL bufferSCONSTRLoad(const char* pBuffer, UDWORD size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_SCONSTR);
  if (!loadConstructStats(pBuffer, size))
    return FALSE;

  if (!allocComponentList(COMP_CONSTRUCT, numConstructStats))
    return FALSE;

  //not interested in this value
  *ppData = nullptr;
  return TRUE;
}

/* Load the ECM stats */
static BOOL bufferSECMLoad(const char* pBuffer, UDWORD size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_SECM);

  if (!loadECMStats(pBuffer, size))
    return FALSE;

  if (!allocComponentList(COMP_ECM, numECMStats))
    return FALSE;

  //not interested in this value
  *ppData = nullptr;
  return TRUE;
}

/* Load the Propulsion stats */
static BOOL bufferSPROPLoad(const char* pBuffer, UDWORD size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_SPROP);

  if (!loadPropulsionStats(pBuffer, size))
    return FALSE;

  if (!allocComponentList(COMP_PROPULSION, numPropulsionStats))
    return FALSE;

  //not interested in this value
  *ppData = nullptr;
  return TRUE;
}

/* Load the Sensor stats */
static BOOL bufferSSENSORLoad(const char* pBuffer, UDWORD size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_SSENSOR);

  if (!loadSensorStats(pBuffer, size))
    return FALSE;

  if (!allocComponentList(COMP_SENSOR, numSensorStats))
    return FALSE;

  //not interested in this value
  *ppData = nullptr;
  return TRUE;
}

/* Load the Repair stats */
static BOOL bufferSREPAIRLoad(const char* pBuffer, UDWORD size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_SREPAIR);

  if (!loadRepairStats(pBuffer, size))
    return FALSE;

  if (!allocComponentList(COMP_REPAIRUNIT, numRepairStats))
    return FALSE;

  //not interested in this value
  *ppData = nullptr;
  return TRUE;
}

/* Load the Brain stats */
static BOOL bufferSBRAINLoad(const char* pBuffer, UDWORD size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_SBRAIN);

  if (!loadBrainStats(pBuffer, size))
    return FALSE;

  if (!allocComponentList(COMP_BRAIN, numBrainStats))
    return FALSE;

  //not interested in this value
  *ppData = nullptr;
  return TRUE;
}

/* Load the PropulsionType stats */
static BOOL bufferSPROPTYPESLoad(const char* pBuffer, UDWORD size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_SPROPTY);

  if (!loadPropulsionTypes(pBuffer, size))
    return FALSE;

  //not interested in this value
  *ppData = nullptr;
  return TRUE;
}

/* Load the propulsion type sound stats */
static BOOL bufferSPROPSNDLoad(const char* pBuffer, UDWORD size, void** ppData)
{
  if (!loadPropulsionSounds(pBuffer, size))
    return FALSE;

  //not interested in this value
  *ppData = nullptr;
  return TRUE;
}

/* Load the SSPECABIL stats */
static BOOL bufferSSPECABILLoad(const char* pBuffer, UDWORD size, void** ppData)
{
  if (!loadSpecialAbility(pBuffer, size))
    return FALSE;

  //not interested in this value
  *ppData = nullptr;
  return TRUE;
}

/* Load the STERRTABLE stats */
static BOOL bufferSTERRTABLELoad(const char* pBuffer, UDWORD size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_STERRT);

  if (!loadTerrainTable(pBuffer, size))
    return FALSE;

  //not interested in this value
  *ppData = nullptr;
  return TRUE;
}

/* Load the body/propulsion IMDs stats */
static BOOL bufferSBPIMDLoad(const char* pBuffer, UDWORD size, void** ppData)
{
  if (!loadBodyPropulsionIMDs(pBuffer, size))
    return FALSE;

  //not interested in this value
  *ppData = nullptr;
  return TRUE;
}

/* Load the weapon sound stats */
static BOOL bufferSWEAPSNDLoad(const char* pBuffer, UDWORD size, void** ppData)
{
  if (!loadWeaponSounds(pBuffer, size))
    return FALSE;

  //not interested in this value
  *ppData = nullptr;
  return TRUE;
}

/* Load the Weapon Effect modifier stats */
static BOOL bufferSWEAPMODLoad(const char* pBuffer, UDWORD size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_SWEAPMOD);

  if (!loadWeaponModifiers(pBuffer, size))
    return FALSE;

  //not interested in this value
  *ppData = nullptr;
  return TRUE;
}

/* Load the Template stats */
static BOOL bufferSTEMPLLoad(const char* pBuffer, UDWORD size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_STEMP);

  if (!loadDroidTemplates(pBuffer, size))
    return FALSE;

  // set a dummy value so the release function gets called
  *ppData = reinterpret_cast<void*>(static_cast<uintptr_t>(1));
  return TRUE;
}

// release the templates
static void dataSTEMPLRelease(const void* pData)
{
  UNUSEDPARAMETER(pData);

  //free the storage allocated to the droid templates
  droidTemplateShutDown();
}

/* Load the Template weapons stats */
static BOOL bufferSTEMPWEAPLoad(const char* pBuffer, UDWORD size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_STEMPWEAP);

  if (!loadDroidWeapons(pBuffer, size))
    return FALSE;

  //not interested in this value
  *ppData = nullptr;
  return TRUE;
}

/* Load the Structure stats */
static BOOL bufferSSTRUCTLoad(const char* pBuffer, UDWORD size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_SSTRUCT);

  if (!loadStructureStats(pBuffer, size))
    return FALSE;

  if (!allocStructLists())
    return FALSE;

  // set a dummy value so the release function gets called
  *ppData = reinterpret_cast<void*>(static_cast<uintptr_t>(1));
  return TRUE;
}

// release the structure stats
static void dataSSTRUCTRelease(const void* pData)
{
  UNUSEDPARAMETER(pData);

  freeStructureLists();
  structureStatsShutDown();
}

/* Load the Structure Weapons stats */
static BOOL bufferSSTRWEAPLoad(const char* pBuffer, UDWORD size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_SSTRWEAP);

  if (!loadStructureWeapons(pBuffer, size))
    return FALSE;

  //not interested in this value
  *ppData = nullptr;
  return TRUE;
}

/* Load the Structure Functions stats */
static BOOL bufferSSTRFUNCLoad(const char* pBuffer, UDWORD size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_STRFUNC);

  if (!loadStructureFunctions(pBuffer, size))
    return FALSE;

  //not interested in this value
  *ppData = nullptr;
  return TRUE;
}

/* Load the Structure strength modifier stats */
static BOOL bufferSSTRMODLoad(const char* pBuffer, UDWORD size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_SSTRMOD);

  if (!loadStructureStrengthModifiers(pBuffer, size))
    return FALSE;

  //not interested in this value
  *ppData = nullptr;
  return TRUE;
}

/* Load the Feature stats */
static BOOL bufferSFEATLoad(const char* pBuffer, UDWORD size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_SFEAT);

  if (!loadFeatureStats(pBuffer, size))
    return FALSE;

  // set a dummy value so the release function gets called
  *ppData = reinterpret_cast<void*>(static_cast<uintptr_t>(1));
  return TRUE;
}

// free the feature stats
static void dataSFEATRelease(const void* pData)
{
  UNUSEDPARAMETER(pData);

  featureStatsShutDown();
}

/* Load the Functions stats */
static BOOL bufferSFUNCLoad(const char* pBuffer, UDWORD size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_SFUNC);

  if (!loadFunctionStats(pBuffer, size))
    return FALSE;

  //adjust max values of stats used in the design screen due to any possible upgrades
  adjustMaxDesignStats();

  // set a dummy value so the release function gets called
  *ppData = reinterpret_cast<void*>(static_cast<uintptr_t>(1));
  return TRUE;
}

// release the function stats
static void dataSFUNCRelease(const void* pData)
{
  UNUSEDPARAMETER(pData);

  FunctionShutDown();
}

// release the research stats
static void dataRESCHRelease(const void* pData)
{
  UNUSEDPARAMETER(pData);

  //free the storage allocated to the stats
  ResearchShutDown();
}

/* Load the Research stats */
static BOOL bufferRESCHLoad(const char* pBuffer, UDWORD size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_RESCH);

  //check to see if already loaded
  if (numResearch > 0)
    //release previous data before loading in the new
    dataRESCHRelease(nullptr);

  if (!loadResearch(pBuffer, size))
    return FALSE;

  // pass back NULL so that can load the same name file for the next campaign
  *ppData = nullptr;
  return TRUE;
}

/* Load the research pre-requisites */
static BOOL bufferRPREREQLoad(const char* pBuffer, UDWORD size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_RPREREQ);

  if (!loadResearchPR(pBuffer, size))
    return FALSE;

  //not interested in this value
  *ppData = nullptr;
  return TRUE;
}

/* Load the research components made redundant */
static BOOL bufferRCOMPREDLoad(const char* pBuffer, UDWORD size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_RCOMPRED);

  if (!loadResearchArtefacts(pBuffer, size, RED_LIST))
    return FALSE;

  //not interested in this value
  *ppData = nullptr;
  return TRUE;
}

/* Load the research component results */
static BOOL bufferRCOMPRESLoad(const char* pBuffer, UDWORD size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_RCOMPRES);

  if (!loadResearchArtefacts(pBuffer, size, RES_LIST))
    return FALSE;

  //not interested in this value
  *ppData = nullptr;
  return TRUE;
}

/* Load the research structures required */
static BOOL bufferRSTRREQLoad(const char* pBuffer, UDWORD size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_RSTRREQ);

  if (!loadResearchStructures(pBuffer, size, REQ_LIST))
    return FALSE;

  //not interested in this value
  *ppData = nullptr;
  return TRUE;
}

/* Load the research structures made redundant */
static BOOL bufferRSTRREDLoad(const char* pBuffer, UDWORD size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_RSTRRED);

  if (!loadResearchStructures(pBuffer, size, RED_LIST))
    return FALSE;

  //not interested in this value
  *ppData = nullptr;
  return TRUE;
}

/* Load the research structure results */
static BOOL bufferRSTRRESLoad(const char* pBuffer, UDWORD size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_RSTRRES);

  if (!loadResearchStructures(pBuffer, size, RES_LIST))
    return FALSE;

  //not interested in this value
  *ppData = nullptr;
  return TRUE;
}

/* Load the research functions */
static BOOL bufferRFUNCLoad(const char* pBuffer, UDWORD size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_RFUNC);

  if (!loadResearchFunctions(pBuffer, size))
    return FALSE;

  //not interested in this value
  *ppData = nullptr;
  return TRUE;
}

/* Load the message viewdata */
static BOOL bufferSMSGLoad(const char* pBuffer, UDWORD size, void** ppData)
{
  VIEWDATA* pViewData = loadViewData(pBuffer, size);
  if (!pViewData)
    return FALSE;

  // set the pointer so the release function gets called with it
  *ppData = static_cast<void*>(pViewData);
  return TRUE;
}

// release the message viewdata
static void dataSMSGRelease(const void* pData) { viewDataShutDown(static_cast<const VIEWDATA*>(pData)); }

/* Load an imd */
static BOOL dataIMDBufferLoad(const char* pBuffer, UDWORD size, void** ppData)
{
  iIMDShape* psIMD;
  char BinaryPieLetters[] = {"BPIE"}; // Header for binary pie files

  const char* pBufferPosition;

  pBufferPosition = pBuffer;

  BOOL BinaryPIE = TRUE;
  // Check for binary PIE files

  for (int Letter = 0; Letter < 4; Letter++)
  {
    if (pBufferPosition[Letter] != BinaryPieLetters[Letter])
    // if any on the letters are incorrect then it can't be a binary pie
    {
      BinaryPIE = FALSE;
      break; // no point in continuing			
    }
  }

  if (BinaryPIE == FALSE)
  {
    psIMD = iV_ProcessIMD(&pBufferPosition, pBuffer + size, "", "",FALSE);
#ifndef FINALBUILD
    tpAddPIE(GetLastResourceFilename(), psIMD);
#endif
    if (psIMD == nullptr)
    {
      Fatal("IMD load failed - {}", GetLastResourceFilename());
    }
  }
  else
  {
    psIMD = iV_ProcessBPIE((iIMDShape*)(pBuffer + 4), size);
#ifndef FINALBUILD
    tpAddPIE(GetLastResourceFilename(), psIMD);
#endif
    if (psIMD == nullptr)
    {
      Fatal("BinaryPIE load failed - {}", GetLastResourceFilename());
    }
  }

  *ppData = psIMD;
  return TRUE;
}

BOOL dataIMGPAGELoad(const char* pBuffer, UDWORD size, void** ppData)
{
  const char* resName = GetLastResourceFilename();

  auto pData = static_cast<IMGPAGE_DATA*>(MALLOC(sizeof(IMGPAGE_DATA)));
  if (!pData)
    return FALSE;
  *pData = {};

  if (dataIsDDS(pBuffer, size))
  {
    // --- DDS path ---
    auto backend = Renderer::GetDX9Backend();
    if (backend == nullptr)
    {
      FREE(pData);
      Fatal("dataIMGPAGELoad: DX9 backend not available for DDS IMGPAGE '{}'", resName);
      return FALSE;
    }

    IDirect3DTexture9* pTexture = nullptr;
    HRESULT hr = DirectX::CreateDDSTextureFromMemory(
      backend->GetDevice(),
      reinterpret_cast<const uint8_t*>(pBuffer), size,
      &pTexture);
    if (FAILED(hr) || pTexture == nullptr)
    {
      FREE(pData);
      DebugTrace("dataIMGPAGELoad: failed to load DDS IMGPAGE '{}' (0x{:x})\n", resName, static_cast<unsigned>(hr));
      return FALSE;
    }

    D3DSURFACE_DESC desc = {};
    hr = pTexture->GetLevelDesc(0, &desc);
    if (FAILED(hr))
    {
      DebugTrace("dataIMGPAGELoad: GetLevelDesc failed for DDS IMGPAGE '{}' (0x{:x})\n", resName, static_cast<unsigned>(hr));
      RELEASE(pTexture);
      FREE(pData);
      return FALSE;
    }

    pData->source   = IMGPAGE_SOURCE_DDS;
    pData->pTexture = pTexture;
    pData->width    = desc.Width;
    pData->height   = desc.Height;
    DebugTrace("dataIMGPAGELoad: loaded DDS IMGPAGE '{}' ({}x{})\n", resName, desc.Width, desc.Height);
  }
  else
  {
    // --- Legacy PCX path ---
    auto psSprite = static_cast<iSprite*>(MALLOC(sizeof(iSprite)));
    if (!psSprite)
    {
      FREE(pData);
      return FALSE;
    }

    if (!iV_PCXLoadMem((int8*)pBuffer, psSprite, nullptr))
    {
      FREE(psSprite);
      FREE(pData);
      Fatal("IMGPAGE load failed for '{}'", resName);
      return FALSE;
    }

    pData->source  = IMGPAGE_SOURCE_PCX;
    pData->pSprite = psSprite;
    pData->width   = psSprite->width;
    pData->height  = psSprite->height;
    DebugTrace("dataIMGPAGELoad: loaded PCX IMGPAGE '{}' ({}x{})\n", resName, psSprite->width, psSprite->height);
  }

  *ppData = pData;
  return TRUE;
}

void dataIMGPAGERelease(const void* pData)
{
  auto pPage = static_cast<const IMGPAGE_DATA*>(pData);
  if (!pPage)
    return;

  if (pPage->source == IMGPAGE_SOURCE_DDS)
  {
    auto pTex = const_cast<IDirect3DTexture9*>(pPage->pTexture);
    RELEASE(pTex);
  }
  else
  {
    if (pPage->pSprite)
    {
      FREE(pPage->pSprite->bmp);
      FREE(pPage->pSprite);
    }
  }

  FREE((void*)pPage);
}

// Tertiles loader. This version for software renderer.
static BOOL dataTERTILESLoad(const char* pBuffer, UDWORD size, void** ppData)
{
  *ppData = nullptr;
  return TRUE;
}

static void dataTERTILESRelease(const void* pData)
{
  auto psSprite = static_cast<const iSprite*>(pData);

  freeTileTextures();
  FREE(psSprite->bmp);
  bTilesPCXLoaded = FALSE;
}

// Tertiles loader. This version for hardware renderer.
static BOOL dataHWTERTILESLoad(const char* pBuffer, UDWORD size, void** ppData)
{
  // tile loader.
  if (bTilesPCXLoaded)
  {
    DebugTrace("Reloading terrain tiles\n");

    if (!pie_PCXLoadMemToBuffer((int8*)pBuffer, &tilesPCX, nullptr))
    {
      Fatal("HWTERTILES reload failed");
      return FALSE;
    }
  }
  else
  {
    DebugTrace("Loading terrain tiles\n");
    if (!iV_PCXLoadMem((int8*)pBuffer, &tilesPCX, nullptr))
    {
      Fatal("HWTERTILES load failed");
      return FALSE;
    }
  }

  getTileRadarColours();
  // make several 256 * 256 pages
  if (bTilesPCXLoaded)
    remakeTileTexturePages(tilesPCX.width, tilesPCX.height,TILE_WIDTH, TILE_HEIGHT, tilesPCX.bmp);
  else
    makeTileTexturePages(tilesPCX.width, tilesPCX.height,TILE_WIDTH, TILE_HEIGHT, tilesPCX.bmp);

  if (bTilesPCXLoaded)
    *ppData = nullptr;
  else
  {
    bTilesPCXLoaded = TRUE;
    *ppData = &tilesPCX;
  }
  DebugTrace("HW Tiles loaded\n");
  return TRUE;
}

static void dataHWTERTILESRelease(const void* pData)
{
  auto psSprite = static_cast<const iSprite*>(pData);

  freeTileTextures();
  FREE(psSprite->bmp);
  bTilesPCXLoaded = FALSE;
  pie_TexShutDown();
}

static BOOL dataIMGLoad(const char* pBuffer, UDWORD size, void** ppData)
{
  IMAGEFILE* ImageFile = iV_LoadImageFile((uint8_t*)pBuffer, size);
  if (ImageFile == nullptr)
    return FALSE;

  *ppData = ImageFile;

  return TRUE;
}

static void dataIMGRelease(const void* pData) { iV_FreeImageFile(static_cast<const IMAGEFILE*>(pData)); }

#define TEXTUREWIDTH (256)
#define TEXTUREHEIGHT (256)

/* Load a texturepage into memory */

static BOOL bufferTexPageLoad(const char* pBuffer, UDWORD size, void** ppData)
{
  char texfile[255];
  SDWORD i;
  const BOOL bIsDDS = dataIsDDS(pBuffer, size);

  // generate a texture page name in "page-xx" format
  strncpy(texfile, GetLastResourceFilename(), 254);
  texfile[254] = 0;
  resToLower(texfile);

  DebugTrace("{} texturepage ...\n", texfile);

  if (strncmp(texfile, "page-", 5) == 0)
  {
    for (i = 5; i < static_cast<SDWORD>(strlen(texfile)); i++)
    {
      if (!isdigit(texfile[i]))
        break;
    }
    texfile[i] = 0;
  }
  SetLastResourceFilename(texfile);
  SetLastResourceHash(texfile);

  DebugTrace("{} texturepage added (len={}, format={})\n", texfile, strlen(texfile), bIsDDS ? "dds" : "pcx");

  // see if this texture page has already been loaded
  if (resPresent("TEXPAGE", texfile))
  {
    if (bIsDDS)
    {
      if (!dataReloadDDSTexturePage(pBuffer, size, texfile))
        return FALSE;
    }
    else
    {
      // replace the old texture page with the new one
      SDWORD id = pie_ReloadTexPage(texfile, (uint8_t*)pBuffer);
      ASSERT_TEXT(id >=0,"pie_ReloadTexPage failed");
    }
    *ppData = nullptr;
  }
  else
  {
    auto NewTexturePage = static_cast<TEXTUREPAGE*>(MALLOC(sizeof(TEXTUREPAGE)));
    if (!NewTexturePage)
      return FALSE;

    NewTexturePage->Texture = nullptr;
    NewTexturePage->Palette = nullptr;
    NewTexturePage->NativeTexture = nullptr;

    if (bIsDDS)
    {
      if (!dataCreateDDSTexturePage(pBuffer, size, NewTexturePage, texfile))
      {
        FREE(NewTexturePage);
        return FALSE;
      }

      *ppData = NewTexturePage;
      return TRUE;
    }

    auto psPal = static_cast<iPalette*>(MALLOC(sizeof(iPalette)));
    if (!psPal)
      return FALSE;

    auto psSprite = static_cast<iSprite*>(MALLOC(sizeof(iSprite)));
    if (!psSprite)
      return FALSE;

    if (!iV_PCXLoadMem((int8*)pBuffer, psSprite, nullptr))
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

    DebugTrace("bufferTexPageLoad: loaded PCX texture page '{}' ({}x{})\n", texfile, psSprite->width, psSprite->height);
    *ppData = NewTexturePage;
  }

  return TRUE;
}

/* Release a texPage */
static void dataTexPageRelease(const void* pData)
{
  auto Tpage = static_cast<TEXTUREPAGE*>(const_cast<void*>(pData));

  // We need to handle null texpage data 
  if (Tpage == nullptr)
    return;

  if (Tpage->NativeTexture != nullptr)
  {
    DebugTrace("dataTexPageRelease: releasing DDS COM texture {:p}\n", static_cast<void*>(Tpage->NativeTexture));
    RELEASE(Tpage->NativeTexture);
  }
  if (Tpage->Texture != nullptr)
  {
    if (Tpage->Texture->bmp != nullptr)
      FREE(Tpage->Texture->bmp);
    FREE(Tpage->Texture);
  }
  if (Tpage->Palette != nullptr)
    FREE(Tpage->Palette);

  FREE(Tpage);
}

/* Load an audio file */
static BOOL dataAudioLoad(const char* pBuffer, UDWORD size, void** ppData)
{
  TRACK* psTrack;

  if (audio_Disabled() == TRUE)
  {
    *ppData = nullptr;
    return TRUE;
  }
  if ((psTrack = static_cast<TRACK*>(audio_LoadTrackFromBuffer((uint8_t*)pBuffer, size))) == nullptr)
    return FALSE;

  /* save track data */
  *ppData = psTrack;

  return TRUE;
}

static void dataAudioRelease(const void* pData)
{
  if (audio_Disabled() == TRUE)
    UNUSEDPARAMETER(pData);
  else
  {
    auto psTrack = static_cast<const TRACK*>(pData);

    
    audio_ReleaseTrack(psTrack);
    FREE((void*)psTrack);
  }
}

/* Load an audio file */
static BOOL dataAudioCfgLoad(const char* pBuffer, UDWORD size, void** ppData)
{
  *ppData = nullptr;

  if (audio_Disabled() == FALSE && ParseResourceFile(pBuffer, size) == FALSE)
    return FALSE;
  return TRUE;
}

/* Load an anim file */
static BOOL dataAnimLoad(const char* pBuffer, UDWORD size, void** ppData)
{
  BASEANIM* psAnim;

  size;

  if ((psAnim = anim_LoadFromBuffer(pBuffer, size)) == nullptr)
    return FALSE;

  /* copy anim for return */
  *ppData = psAnim;

  return TRUE;
}

/* Load an audio config file */
static BOOL dataAnimCfgLoad(const char* pBuffer, UDWORD size, void** ppData)
{
  *ppData = nullptr;

  if (ParseResourceFile(pBuffer, size) == FALSE)
    return FALSE;

  return TRUE;
}

static void dataAnimRelease(const void* pData)
{
  anim_ReleaseAnim(static_cast<const BASEANIM*>(pData));
}

/* Load a string resource file */
static BOOL dataStrResLoad(const char* pBuffer, UDWORD size, void** ppData)
{
  // recreate the string resource if it was freed by a WRF release
  if (psStringRes == nullptr)
  {
    if (!stringsInitialize())
      return FALSE;
  }

  if (!strresLoad(psStringRes, pBuffer, size))
    return FALSE;

  *ppData = psStringRes;
  return TRUE;
}

static void dataStrResRelease([[maybe_unused]] const void* pData)
{
  if (psStringRes != nullptr)
  {
    strresDestroy(psStringRes);
    psStringRes = nullptr;
  }
}

/* Load a script file */
// All scripts, binary or otherwise are now passed through this routine
static BOOL dataScriptLoad(const char* pBuffer, UDWORD size, void** ppData)
{
  SCRIPT_CODE* psProg = nullptr;
  BLOCK_HEAP* psHeap;
  BOOL printHack = FALSE;

  calcCheatHash(pBuffer, size,CHEAT_SCRIPT);

#ifndef NOSCRIPT
  DebugTrace("COMPILING SCRIPT ...{}\n", GetLastResourceFilename());
  // make sure the memory system uses normal malloc for a compile
  psHeap = memGetBlockHeap();
  memSetBlockHeap(nullptr);

  if (!scriptCompile(pBuffer, size, &psProg, SCRIPTTYPE)) // see script.h
  {
    Fatal("Script {} did not compile", GetLastResourceFilename());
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
static BOOL dataScriptLoadVals(const char* pBuffer, UDWORD size, void** ppData)
{
  *ppData = nullptr;

  calcCheatHash(pBuffer, size,CHEAT_SCRIPTVAL);

  // don't load anything if a saved game is being loaded
  if (saveFlag)
    return TRUE;

  DebugTrace("Loading script data {}\n", GetLastResourceFilename());

  if (!scrvLoad(pBuffer, size))
    return FALSE;

  *ppData = nullptr;
  return TRUE;
}

static BOOL dataSaveGameLoad(char* pFile, void** ppData)
{
  if (!stageTwoInitialize())
    return FALSE;

  if (!loadGameInit(pFile,TRUE))
    return FALSE;
  if (!loadGame(pFile, !KEEPOBJECTS, FREEMEM,TRUE))
    return FALSE;

  if (!newMapInitialize())
    return FALSE;

  //not interested in this value
  *ppData = nullptr;
  return TRUE;
}

// New reduced resource type ... 
// These are statically defined in data.c
// this is also defined in frameresource.c - needs moving to a .h file
using RES_TYPE_MIN = struct
{
  const char* aType;     // points to the string defining the type (e.g. SCRIPT) - NULL indicates end of list
  RES_BUFFERLOAD buffLoad; // routine to process the data for this type 
  RES_FREE release;        // routine to release the data (NULL indicates none)
  void* ResourceData;      // Linked list of data - set to null initially
  UDWORD HashedType;       // hashed version of aType
};

static RES_TYPE_MIN ResourceTypes[] = {
  {"SWEAPON", bufferSWEAPONLoad, nullptr},
  {"SBODY", bufferSBODYLoad, dataReleaseStats},
  {"SBRAIN", bufferSBRAINLoad, nullptr},
  {"SPROP", bufferSPROPLoad, nullptr},
  {"SSENSOR", bufferSSENSORLoad, nullptr},
  {"SECM", bufferSECMLoad, nullptr},
  {"SREPAIR", bufferSREPAIRLoad, nullptr},
  {"SCONSTR", bufferSCONSTRLoad, nullptr},
  {"SPROPTYPES", bufferSPROPTYPESLoad, nullptr},
  {"SPROPSND", bufferSPROPSNDLoad, nullptr},
  {"STERRTABLE", bufferSTERRTABLELoad, nullptr},
  {"SSPECABIL", bufferSSPECABILLoad, nullptr},
  {"SBPIMD", bufferSBPIMDLoad, nullptr},
  {"SWEAPSND", bufferSWEAPSNDLoad, nullptr},
  {"SWEAPMOD", bufferSWEAPMODLoad, nullptr},
  {"STEMPL", bufferSTEMPLLoad, dataSTEMPLRelease},
  //template and associated files
  {"STEMPWEAP", bufferSTEMPWEAPLoad, nullptr},
  //{"STEMPPROG", bufferSTEMPPROGLoad, NULL},
  {"SSTRUCT", bufferSSTRUCTLoad, dataSSTRUCTRelease},
  //structure stats and associated files
  {"SSTRFUNC", bufferSSTRFUNCLoad, nullptr},
  {"SSTRWEAP", bufferSSTRWEAPLoad, nullptr},
  {"SSTRMOD", bufferSSTRMODLoad, nullptr},
  {"SFEAT", bufferSFEATLoad, dataSFEATRelease},
  //feature stats file
  {"SFUNC", bufferSFUNCLoad, dataSFUNCRelease},
  //function stats file
  {"RESCH", bufferRESCHLoad, dataRESCHRelease},
  //research stats files
  {"RPREREQ", bufferRPREREQLoad, nullptr},
  {"RCOMPRED", bufferRCOMPREDLoad, nullptr},
  {"RCOMPRES", bufferRCOMPRESLoad, nullptr},
  {"RSTRREQ", bufferRSTRREQLoad, nullptr},
  {"RSTRRED", bufferRSTRREDLoad, nullptr},
  {"RSTRRES", bufferRSTRRESLoad, nullptr},
  {"RFUNC", bufferRFUNCLoad, nullptr},
  {"SMSG", bufferSMSGLoad, dataSMSGRelease},
  {"SCRIPT", dataScriptLoad, (RES_FREE)scriptFreeCode},
  {"SCRIPTVAL", dataScriptLoadVals, nullptr},
  {"STR_RES", dataStrResLoad, dataStrResRelease},
  {"IMGPAGE", dataIMGPAGELoad, dataIMGPAGERelease},
  {"TERTILES", dataTERTILESLoad, dataTERTILESRelease},
  {"HWTERTILES", dataHWTERTILESLoad, dataHWTERTILESRelease},
  {"AUDIOCFG", dataAudioCfgLoad, nullptr},
  {"WAV", dataAudioLoad, dataAudioRelease},
  {"ANI", dataAnimLoad, dataAnimRelease},
  {"ANIMCFG", dataAnimCfgLoad, nullptr},
  {"IMG", dataIMGLoad, dataIMGRelease},
  {"TEXPAGE", bufferTexPageLoad, dataTexPageRelease},
  {"IMD", dataIMDBufferLoad, (RES_FREE)iV_IMDRelease},
  {nullptr, nullptr, nullptr} // indicates end of list
};

/* Pass all the data loading functions to the framework library */
BOOL dataInitLoadFuncs(void)
{
  // init the cheat system
  resetCheatHash();

  RES_TYPE_MIN* CurrentType = ResourceTypes; // point to the first entry

  // While there are still some entries in the list
  while (true)
  {
    if (CurrentType->aType == nullptr)
      break; // if we are at end of list exit 

    if (!resAddBufferLoad(CurrentType->aType, CurrentType->buffLoad, CurrentType->release))
      return FALSE; // error whilst adding a buffer load
    CurrentType++;
  }

  // Now add the only file load left!
  if (!resAddFileLoad("SAVEGAME", dataSaveGameLoad, nullptr))
    return FALSE;

  return TRUE;
}
