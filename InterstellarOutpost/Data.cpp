#include "pch.h"
#include "Data.h"
#include "anim.h"
#include "LegacyAudio.h"
#include "BitImage.h"
#include "CMORenderer.h"
#include "Droid.h"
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
#include "Json.h"
#include "piedef.h"
#include "Research.h"
#include "Renderer.h"
#include "Script.h"
#include "ScriptVals.h"
#include "Stats.h"
#include "Structure.h"
#include "tex.h"
#include "Text.h"
#include "Texture.h"
#include "Radar.h"
#include "DX12DrawLayer.h"

// DX12 path: load DDS texture-page data into the DX12 draw layer and map its
// game texture-page slot. Shared by texture-page create and reload.
static bool dataLoadTexturePageDX12(const char* pBuffer, uint32_t size, const char* texfile)
{
  const int textureIndex = DX12DrawLayer::LoadTextureFromMemory(reinterpret_cast<const uint8_t*>(pBuffer), size);
  if (textureIndex < 0)
  {
    DebugTrace("dataLoadTexturePageDX12: DDS load failed for '{}'\n", texfile);
    return false;
  }

  uint32_t width = 0;
  uint32_t height = 0;
  DX12DrawLayer::GetTextureSize(textureIndex, width, height);

  const int slot = pie_AddNativeTextureToTexPages(nullptr, width, height, texfile, iV_TEX_TYPE_DDS, true);
  if (slot < 0)
    return false;

  DX12DrawLayer::SetTexturePage(slot, textureIndex);
  DebugTrace("dataLoadTexturePageDX12: '{}' -> slot {} ({}x{})\n", texfile, slot, width, height);
  return true;
}

static bool dataCreateTexturePage(const char* pBuffer, uint32_t size, TEXTUREPAGE* NewTexturePage, const char* texfile)
{
  (void)NewTexturePage;
  return dataLoadTexturePageDX12(pBuffer, size, texfile);
}

static bool dataReloadTexturePage(const char* pBuffer, uint32_t size, const char* texfile)
{
  return dataLoadTexturePageDX12(pBuffer, size, texfile);
}

// whether a save game is currently being loaded
static bool saveFlag = false;
extern char aCurrResDir[255]; // Arse

uint32_t cheatHash[CHEAT_MAXCHEAT];

static void calcCheatHash(const char* pBuffer, uint32_t size, uint32_t cheat)
{
  if (!bMultiPlayer)
    return;

  // create the hash for that data block.
  cheatHash[cheat] = cheatHash[cheat] ^ NEThashBuffer((uint8_t*)pBuffer, size);
}

void resetCheatHash()
{
  for (uint32_t i = 0; i < CHEAT_MAXCHEAT; i++)
    cheatHash[i] = 0;
}

void dataSetSaveFlag(void) { saveFlag = true; }
void dataClearSaveFlag(void) { saveFlag = false; }

/* Load the body stats */
static bool bufferSBODYLoad(const char* pBuffer, uint32_t size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_SBODY);
  if (!loadBodyStats(pBuffer, size))
    return false;

  if (!allocComponentList(COMP_BODY, numBodyStats))
    return false;

  // set a dummy value so the release function gets called
  *ppData = reinterpret_cast<void*>(static_cast<uintptr_t>(1));
  return true;
}

static void dataReleaseStats(const void* pData)
{
  UNUSEDPARAMETER(pData);

  freeComponentLists();
  statsShutDown();
}

/* Load the weapon stats */
static bool bufferSWEAPONLoad(const char* pBuffer, uint32_t size, void** ppData)
{
  calcCheatHash(pBuffer, size, CHEAT_SWEAPON);
  if (!loadWeaponStats(pBuffer, size))
    return false;

  if (!allocComponentList(COMP_WEAPON, numWeaponStats))
    return false;

  //not interested in this value
  *ppData = nullptr;
  return true;
}

/* Load the constructor stats */
static bool bufferSCONSTRLoad(const char* pBuffer, uint32_t size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_SCONSTR);
  if (!loadConstructStats(pBuffer, size))
    return false;

  if (!allocComponentList(COMP_CONSTRUCT, numConstructStats))
    return false;

  //not interested in this value
  *ppData = nullptr;
  return true;
}

/* Load the ECM stats */
static bool bufferSECMLoad(const char* pBuffer, uint32_t size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_SECM);

  if (!loadECMStats(pBuffer, size))
    return false;

  if (!allocComponentList(COMP_ECM, numECMStats))
    return false;

  //not interested in this value
  *ppData = nullptr;
  return true;
}

/* Load the Propulsion stats */
static bool bufferSPROPLoad(const char* pBuffer, uint32_t size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_SPROP);

  if (!loadPropulsionStats(pBuffer, size))
    return false;

  if (!allocComponentList(COMP_PROPULSION, numPropulsionStats))
    return false;

  //not interested in this value
  *ppData = nullptr;
  return true;
}

/* Load the Sensor stats */
static bool bufferSSENSORLoad(const char* pBuffer, uint32_t size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_SSENSOR);

  if (!loadSensorStats(pBuffer, size))
    return false;

  if (!allocComponentList(COMP_SENSOR, numSensorStats))
    return false;

  //not interested in this value
  *ppData = nullptr;
  return true;
}

/* Load the Repair stats */
static bool bufferSREPAIRLoad(const char* pBuffer, uint32_t size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_SREPAIR);

  if (!loadRepairStats(pBuffer, size))
    return false;

  if (!allocComponentList(COMP_REPAIRUNIT, numRepairStats))
    return false;

  //not interested in this value
  *ppData = nullptr;
  return true;
}

/* Load the Brain stats */
static bool bufferSBRAINLoad(const char* pBuffer, uint32_t size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_SBRAIN);

  if (!loadBrainStats(pBuffer, size))
    return false;

  if (!allocComponentList(COMP_BRAIN, numBrainStats))
    return false;

  //not interested in this value
  *ppData = nullptr;
  return true;
}

/* Load the PropulsionType stats */
static bool bufferSPROPTYPESLoad(const char* pBuffer, uint32_t size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_SPROPTY);

  if (!loadPropulsionTypes(pBuffer, size))
    return false;

  //not interested in this value
  *ppData = nullptr;
  return true;
}

/* Load the propulsion type sound stats */
static bool bufferSPROPSNDLoad(const char* pBuffer, uint32_t size, void** ppData)
{
  if (!loadPropulsionSounds(pBuffer, size))
    return false;

  //not interested in this value
  *ppData = nullptr;
  return true;
}

/* Load the SSPECABIL stats */
static bool bufferSSPECABILLoad(const char* pBuffer, uint32_t size, void** ppData)
{
  if (!loadSpecialAbility(pBuffer, size))
    return false;

  //not interested in this value
  *ppData = nullptr;
  return true;
}

/* Load the STERRTABLE stats */
static bool bufferSTERRTABLELoad(const char* pBuffer, uint32_t size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_STERRT);

  if (!loadTerrainTable(pBuffer, size))
    return false;

  //not interested in this value
  *ppData = nullptr;
  return true;
}

/* Load the body/propulsion IMDs stats */
static bool bufferSBPIMDLoad(const char* pBuffer, uint32_t size, void** ppData)
{
  if (!loadBodyPropulsionIMDs(pBuffer, size))
    return false;

  //not interested in this value
  *ppData = nullptr;
  return true;
}

/* Load the weapon sound stats */
static bool bufferSWEAPSNDLoad(const char* pBuffer, uint32_t size, void** ppData)
{
  if (!loadWeaponSounds(pBuffer, size))
    return false;

  //not interested in this value
  *ppData = nullptr;
  return true;
}

/* Load the Weapon Effect modifier stats */
static bool bufferSWEAPMODLoad(const char* pBuffer, uint32_t size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_SWEAPMOD);

  if (!loadWeaponModifiers(pBuffer, size))
    return false;

  //not interested in this value
  *ppData = nullptr;
  return true;
}

/* Load the Template stats */
static bool bufferSTEMPLLoad(const char* pBuffer, uint32_t size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_STEMP);

  if (!loadDroidTemplates(pBuffer, size))
    return false;

  // set a dummy value so the release function gets called
  *ppData = reinterpret_cast<void*>(static_cast<uintptr_t>(1));
  return true;
}

// release the templates
static void dataSTEMPLRelease(const void* pData)
{
  UNUSEDPARAMETER(pData);

  //free the storage allocated to the droid templates
  droidTemplateShutDown();
}

/* Load the Template weapons stats */
static bool bufferSTEMPWEAPLoad(const char* pBuffer, uint32_t size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_STEMPWEAP);

  if (!loadDroidWeapons(pBuffer, size))
    return false;

  //not interested in this value
  *ppData = nullptr;
  return true;
}

/* Load the Structure stats */
static bool bufferSSTRUCTLoad(const char* pBuffer, uint32_t size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_SSTRUCT);

  if (!loadStructureStats(pBuffer, size))
    return false;

  if (!allocStructLists())
    return false;

  // set a dummy value so the release function gets called
  *ppData = reinterpret_cast<void*>(static_cast<uintptr_t>(1));
  return true;
}

// release the structure stats
static void dataSSTRUCTRelease(const void* pData)
{
  UNUSEDPARAMETER(pData);

  freeStructureLists();
  structureStatsShutDown();
}

/* Load the Structure Weapons stats */
static bool bufferSSTRWEAPLoad(const char* pBuffer, uint32_t size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_SSTRWEAP);

  if (!loadStructureWeapons(pBuffer, size))
    return false;

  //not interested in this value
  *ppData = nullptr;
  return true;
}

/* Load the Structure Functions stats */
static bool bufferSSTRFUNCLoad(const char* pBuffer, uint32_t size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_STRFUNC);

  if (!loadStructureFunctions(pBuffer, size))
    return false;

  //not interested in this value
  *ppData = nullptr;
  return true;
}

/* Load the Structure strength modifier stats */
static bool bufferSSTRMODLoad(const char* pBuffer, uint32_t size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_SSTRMOD);

  if (!loadStructureStrengthModifiers(pBuffer, size))
    return false;

  //not interested in this value
  *ppData = nullptr;
  return true;
}

/* Load the Feature stats */
static bool bufferSFEATLoad(const char* pBuffer, uint32_t size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_SFEAT);

  if (!loadFeatureStats(pBuffer, size))
    return false;

  // set a dummy value so the release function gets called
  *ppData = reinterpret_cast<void*>(static_cast<uintptr_t>(1));
  return true;
}

// free the feature stats
static void dataSFEATRelease(const void* pData)
{
  UNUSEDPARAMETER(pData);

  featureStatsShutDown();
}

/* Load the Functions stats */
static bool bufferSFUNCLoad(const char* pBuffer, uint32_t size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_SFUNC);

  if (!loadFunctionStats(pBuffer, size))
    return false;

  //adjust max values of stats used in the design screen due to any possible upgrades
  adjustMaxDesignStats();

  // set a dummy value so the release function gets called
  *ppData = reinterpret_cast<void*>(static_cast<uintptr_t>(1));
  return true;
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
static bool bufferRESCHLoad(const char* pBuffer, uint32_t size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_RESCH);

  //check to see if already loaded
  if (numResearch > 0)
    //release previous data before loading in the new
    dataRESCHRelease(nullptr);

  if (!loadResearch(pBuffer, size))
    return false;

  // pass back NULL so that can load the same name file for the next campaign
  *ppData = nullptr;
  return true;
}

/* Load the research pre-requisites */
static bool bufferRPREREQLoad(const char* pBuffer, uint32_t size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_RPREREQ);

  if (!loadResearchPR(pBuffer, size))
    return false;

  //not interested in this value
  *ppData = nullptr;
  return true;
}

/* Load the research components made redundant */
static bool bufferRCOMPREDLoad(const char* pBuffer, uint32_t size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_RCOMPRED);

  if (!loadResearchArtefacts(pBuffer, size, RED_LIST))
    return false;

  //not interested in this value
  *ppData = nullptr;
  return true;
}

/* Load the research component results */
static bool bufferRCOMPRESLoad(const char* pBuffer, uint32_t size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_RCOMPRES);

  if (!loadResearchArtefacts(pBuffer, size, RES_LIST))
    return false;

  //not interested in this value
  *ppData = nullptr;
  return true;
}

/* Load the research structures required */
static bool bufferRSTRREQLoad(const char* pBuffer, uint32_t size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_RSTRREQ);

  if (!loadResearchStructures(pBuffer, size, REQ_LIST))
    return false;

  //not interested in this value
  *ppData = nullptr;
  return true;
}

/* Load the research structures made redundant */
static bool bufferRSTRREDLoad(const char* pBuffer, uint32_t size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_RSTRRED);

  if (!loadResearchStructures(pBuffer, size, RED_LIST))
    return false;

  //not interested in this value
  *ppData = nullptr;
  return true;
}

/* Load the research structure results */
static bool bufferRSTRRESLoad(const char* pBuffer, uint32_t size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_RSTRRES);

  if (!loadResearchStructures(pBuffer, size, RES_LIST))
    return false;

  //not interested in this value
  *ppData = nullptr;
  return true;
}

/* Load the research functions */
static bool bufferRFUNCLoad(const char* pBuffer, uint32_t size, void** ppData)
{
  calcCheatHash(pBuffer, size,CHEAT_RFUNC);

  if (!loadResearchFunctions(pBuffer, size))
    return false;

  //not interested in this value
  *ppData = nullptr;
  return true;
}

/* Load the message viewdata */
static bool bufferSMSGLoad(const char* pBuffer, uint32_t size, void** ppData)
{
  VIEWDATA* pViewData = loadViewData(pBuffer, size);
  if (!pViewData)
    return false;

  // set the pointer so the release function gets called with it
  *ppData = static_cast<void*>(pViewData);
  return true;
}

// release the message viewdata
static void dataSMSGRelease(const void* pData) { viewDataShutDown(static_cast<const VIEWDATA*>(pData)); }

// Build an iIMDShape from a parsed CMO. Geometry rendering goes through the
// GpuModel (pCmoModel); this fills in the metadata the rest of the game reads
// off an iIMDShape: bounding box / radii / sphere (recomputed from the CMO
// vertices with the same code the PIE loader uses), the connector list,
// numFrames/animInterval, and a flattened points array for the few sites that
// still index points[] (flattenImd, the multiplayer build flash). polys / BSP
// stay null -- nothing reads them once pie_Draw3DShape dispatches to CMO.
static iIMDShape* buildIMDShapeFromCMO(const CMO::Model& model, CMO::GpuModel* gpu)
{
  auto* s = static_cast<iIMDShape*>(calloc(1, sizeof(iIMDShape)));
  if (s == nullptr)
    return nullptr;

  s->flags = 0;     // not binary / not xeffect: iV_IMDRelease frees points + connectors
  s->m_texpage = 0; // texture page id unused by game code; CMO carries the texture by name
  s->pCmoModel = gpu;

  const std::vector<CMO::ModelMesh>& meshes = model.Meshes();

  // Flatten the CMO vertex buffers into a deduplicated point list. gltf2cmo
  // splits shared points per face (distinct normal/uv), so the raw vertex
  // count is much higher than the PIE's; merging by position brings it back
  // to the original point count, which matters because flattenImd caps at
  // MAX_FLATTEN_POINTS (255) -- the count the source PIE was authored to.
  std::vector<iVector> pts;
  for (const CMO::ModelMesh& mesh : meshes)
    for (const std::vector<CMO::Vertex>& vb : mesh.vertexBuffers)
      for (const CMO::Vertex& v : vb)
        pts.push_back({static_cast<int32>(v.position.x),
                       static_cast<int32>(v.position.y),
                       static_cast<int32>(v.position.z)});

  const auto less = [](const iVector& a, const iVector& b)
  {
    if (a.x != b.x) return a.x < b.x;
    if (a.y != b.y) return a.y < b.y;
    return a.z < b.z;
  };
  const auto same = [](const iVector& a, const iVector& b)
  { return a.x == b.x && a.y == b.y && a.z == b.z; };
  std::sort(pts.begin(), pts.end(), less);
  pts.erase(std::unique(pts.begin(), pts.end(), same), pts.end());

  s->npoints = static_cast<int>(pts.size());
  if (!pts.empty())
  {
    s->points = static_cast<iVector*>(malloc(sizeof(iVector) * pts.size()));
    if (s->points == nullptr)
    {
      free(s);
      return nullptr;
    }
    std::memcpy(s->points, pts.data(), sizeof(iVector) * pts.size());
  }

  // Bounds come precomputed in the CMO (gltf2cmo runs the same algorithm as
  // iV_IMDComputeBounds), so no load-time recompute is needed.
  const CMO::IMDBounds b = meshes.empty() ? CMO::IMDBounds{} : meshes[0].imdBounds;
  s->xmin = b.xmin; s->xmax = b.xmax;
  s->ymin = b.ymin; s->ymax = b.ymax;
  s->zmin = b.zmin; s->zmax = b.zmax;
  s->radius = b.radius;
  s->sradius = b.sradius;
  s->visRadius = b.visRadius;
  s->oradius = b.oradius;
  s->ocen = {b.ocenX, b.ocenY, b.ocenZ};

  if (!meshes.empty() && !meshes[0].connectors.empty())
  {
    const std::vector<CMO::Connector>& conns = meshes[0].connectors;
    s->connectors = static_cast<iVector*>(malloc(sizeof(iVector) * conns.size()));
    if (s->connectors != nullptr)
    {
      s->nconnectors = static_cast<int>(conns.size());
      for (size_t i = 0; i < conns.size(); ++i)
        s->connectors[i] = {static_cast<int32>(conns[i].position.x),
                            static_cast<int32>(conns[i].position.y),
                            static_cast<int32>(conns[i].position.z)};
    }
  }

  if (!meshes.empty())
  {
    s->numFrames = static_cast<uint16_t>(meshes[0].numFrames);
    s->animInterval = static_cast<uint16_t>(meshes[0].animInterval);
  }

  return s;
}

/* Load an imd */
static bool dataIMDBufferLoad(const char* pBuffer, uint32_t size, void** ppData)
{
  // Derive the matching .cmo from the resource filename. aCurrResDir is the
  // Assets-relative subdirectory ("Features\", "Components\Bodies\", ...) and
  // LastResourceFilename is the bare lowercased basename ("mislick.pie").
  CMO::GpuModel* gpu = nullptr;
  std::wstring cmoPath;
  {
    const char*  resFile = GetLastResourceFilename();
    const size_t resLen = std::strlen(resFile);
    if (resLen >= 4 && _stricmp(resFile + resLen - 4, ".pie") == 0)
    {
      std::string relPath(aCurrResDir);
      relPath.append(resFile, resLen - 4);
      relPath.append(".cmo");
      cmoPath.assign(relPath.begin(), relPath.end());
      gpu = CMO::GetOrLoadModel(cmoPath);
    }
  }

  // Migration path: when a CMO exists, build the iIMDShape entirely from it
  // and ignore the PIE bytes. The .pie file is still on disk (the resource
  // system loaded it to reach here) but its contents are unused; this lets
  // the CMO-sourced metadata be validated in-game before the PIE files and
  // loader are removed.
  if (gpu != nullptr)
  {
    std::unique_ptr<CMO::Model> model = CMO::Model::Load(cmoPath);
    if (model != nullptr)
    {
      if (iIMDShape* psIMD = buildIMDShapeFromCMO(*model, gpu))
      {
        *ppData = psIMD;
        return true;
      }
    }
    // fall through to the PIE parse if the CMO model failed to build
  }

  // Legacy fallback: parse the PIE itself.
  iIMDShape* psIMD;
  char BinaryPieLetters[] = {"BPIE"}; // Header for binary pie files

  const char* pBufferPosition = pBuffer;

  bool BinaryPIE = true;
  for (int Letter = 0; Letter < 4; Letter++)
  {
    if (pBufferPosition[Letter] != BinaryPieLetters[Letter])
    {
      BinaryPIE = false;
      break;
    }
  }

  if (BinaryPIE == false)
  {
    psIMD = iV_ProcessIMD(&pBufferPosition, pBuffer + size);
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

  psIMD->pCmoModel = gpu; // may be null; pie_Draw3DShape then uses the IMD path

  *ppData = psIMD;
  return true;
}

bool dataIMGPAGELoad(const char* pBuffer, uint32_t size, void** ppData)
{
  const char* resName = GetLastResourceFilename();

  auto pData = static_cast<IMGPAGE_DATA*>(malloc(sizeof(IMGPAGE_DATA)));
  if (!pData)
    return false;
  *pData = {};

  const int textureIndex = DX12DrawLayer::LoadTextureFromMemory(reinterpret_cast<const uint8_t*>(pBuffer), size);
  if (textureIndex < 0)
  {
    free(pData);
    DebugTrace("dataIMGPAGELoad: DX12 DDS load failed for IMGPAGE '{}'\n", resName);
    return false;
  }
  DX12DrawLayer::GetTextureSize(textureIndex, pData->width, pData->height);
  pData->dx12TextureIndex = textureIndex;
  *ppData = pData;
  return true;
}

void dataIMGPAGERelease(const void* pData)
{
  // The DDS texture itself lives in the DX12 draw layer's registry; only the
  // IMGPAGE_DATA wrapper allocated by dataIMGPAGELoad needs to be freed here.
  free(const_cast<void*>(pData));
}

// Sample per-tile average colours for the radar from the terrain atlas DDS
// buffer. GPU textures are not CPU-readable, so the source file is read
// directly: the atlas is uncompressed 32-bit BGRA with pixel data at byte 128.
static void sampleTileRadarColours(const uint8_t* pBuffer, uint32_t size, uint32_t width, uint32_t height)
{
  if (size < 128 + width * height * 4)
  {
    DebugTrace("sampleTileRadarColours: unexpected atlas size; radar colours skipped (size={})\n", size);
    return;
  }

  const uint8_t* pixels = pBuffer + 128;
  const uint32_t pitch = width * 4;
  const uint32_t tw = 64;
  const uint32_t th = 64;
  const uint32_t samples = 8;
  const uint32_t stepX = tw / samples;
  const uint32_t stepY = th / samples;
  const uint32_t startX = stepX / 2;
  const uint32_t startY = stepY / 2;
  for (uint32_t t = 0; t < MAX_TILES; t++)
  {
    const uint32_t col = tileTexInfo[t].xOffset;
    const uint32_t row = tileTexInfo[t].yOffset;
    if ((col + 1) * tw > width || (row + 1) * th > height)
    {
      setTileRadarColour(t, 0xFF000000);
      continue;
    }
    uint32_t rSum = 0, gSum = 0, bSum = 0;
    for (uint32_t sy = 0; sy < samples; sy++)
    {
      const uint32_t y = row * th + startY + sy * stepY;
      const uint8_t* line = pixels + y * pitch;
      for (uint32_t sx = 0; sx < samples; sx++)
      {
        const uint32_t x = col * tw + startX + sx * stepX;
        const uint8_t* px = line + x * 4;
        bSum += px[0];
        gSum += px[1];
        rSum += px[2];
      }
    }
    const uint32_t n = samples * samples;
    const uint8_t r = static_cast<uint8_t>(rSum / n);
    const uint8_t g = static_cast<uint8_t>(gSum / n);
    const uint8_t b = static_cast<uint8_t>(bSum / n);
    setTileRadarColour(t, 0xFF000000u | (r << 16) | (g << 8) | b);
  }
}

// Terrain tile atlas loader — single DDS page.
static bool dataTERTILESLoad(const char* pBuffer, uint32_t size, void** ppData)
{
  DebugTrace("Loading terrain tiles (DDS)\n");

  const int textureIndex = DX12DrawLayer::LoadTextureFromMemory(
    reinterpret_cast<const uint8_t*>(pBuffer), size);
  if (textureIndex < 0)
    Fatal("dataTERTILESLoad: DX12 DDS load failed");

  uint32_t width = 0, height = 0;
  DX12DrawLayer::GetTextureSize(textureIndex, width, height);

  const int slot = pie_AddNativeTextureToTexPages(nullptr, width, height, "terrain", iV_TEX_TYPE_DDS, false);
  if (slot < 0)
    Fatal("dataTERTILESLoad: pie_AddNativeTextureToTexPages failed");
  DX12DrawLayer::SetTexturePage(slot, textureIndex);

  buildTileIndexes();
  for (uint32_t i = 0; i < MAX_TILES; i++)
    tileTexInfo[i].texPage = slot;

  sampleTileRadarColours(reinterpret_cast<const uint8_t*>(pBuffer), size, width, height);

  DebugTrace("Tiles loaded (DX12 DDS, {}x{}, slot {})\n", width, height, slot);
  *ppData = nullptr; // no native texture to own in DX12 mode
  return true;
}

static void dataTERTILESRelease(const void* pData)
{
  UNUSEDPARAMETER(pData);
}

static bool dataIMGLoad(const char* pBuffer, uint32_t size, void** ppData)
{
  IMAGEFILE* ImageFile = iV_LoadImageFile((uint8_t*)pBuffer, size);
  if (ImageFile == nullptr)
    return false;

  *ppData = ImageFile;

  return true;
}

static void dataIMGRelease(const void* pData) { iV_FreeImageFile(static_cast<const IMAGEFILE*>(pData)); }

#define TEXTUREWIDTH (256)
#define TEXTUREHEIGHT (256)

/* Load a texturepage into memory */
static bool bufferTexPageLoad(const char* pBuffer, uint32_t size, void** ppData)
{
  char texfile[255];
  int32_t i;

  // generate a texture page name in "page-xx" format
  strncpy(texfile, GetLastResourceFilename(), 254);
  texfile[254] = 0;
  resToLower(texfile);

  DebugTrace("{} texturepage ...\n", texfile);

  if (strncmp(texfile, "page-", 5) == 0)
  {
    for (i = 5; i < static_cast<int32_t>(strlen(texfile)); i++)
    {
      if (!isdigit(texfile[i]))
        break;
    }
    texfile[i] = 0;
  }
  SetLastResourceFilename(texfile);
  SetLastResourceHash(texfile);

  DebugTrace("{} texturepage added (len={}, format=dds)\n", texfile, strlen(texfile));

  // see if this texture page has already been loaded
  if (resPresent("TEXPAGE", texfile))
  {
    if (!dataReloadTexturePage(pBuffer, size, texfile))
      return false;
    *ppData = nullptr;
  }
  else
  {
    auto NewTexturePage = static_cast<TEXTUREPAGE*>(malloc(sizeof(TEXTUREPAGE)));
    if (!NewTexturePage)
      return false;

    if (!dataCreateTexturePage(pBuffer, size, NewTexturePage, texfile))
    {
      free(NewTexturePage);
      return false;
    }

    *ppData = NewTexturePage;
  }

  return true;
}

/* Release a texPage */
static void dataTexPageRelease(const void* pData)
{
  auto Tpage = static_cast<TEXTUREPAGE*>(const_cast<void*>(pData));

  if (Tpage == nullptr)
    return;

  free(Tpage);
}

/* Load an audio file */
static bool dataAudioLoad(const char* pBuffer, uint32_t size, void** ppData)
{
  TRACK* psTrack;

  if (audio_Disabled() == true)
  {
    *ppData = nullptr;
    return true;
  }
  if ((psTrack = static_cast<TRACK*>(audio_LoadTrackFromBuffer((uint8_t*)pBuffer, size))) == nullptr)
    return false;

  /* save track data */
  *ppData = psTrack;

  return true;
}

static void dataAudioRelease(const void* pData)
{
  if (audio_Disabled() == true)
    UNUSEDPARAMETER(pData);
  else
  {
    auto psTrack = static_cast<const TRACK*>(pData);

    
    audio_ReleaseTrack(psTrack);
    free((void*)psTrack);
  }
}

/* Narrow a JSON wide string into a fixed-size buffer, truncating if necessary */
static void jsonCopyString(char* pDest, size_t destSize, const std::wstring& src)
{
  size_t count = src.size();
  if (count > destSize - 1)
    count = destSize - 1;
  for (size_t i = 0; i < count; i++)
    pDest[i] = static_cast<char>(src[i]);
  pDest[count] = '\0';
}

/* Load an audio config file (JSON) */
static bool dataAudioCfgLoad(const char* pBuffer, uint32_t size, void** ppData)
{
  *ppData = nullptr;

  /* carry on without audio if it is disabled */
  if (audio_Disabled() == true)
    return true;

  std::wstring text = jsonWiden(pBuffer, size);
  JsonValue root;
  std::wstring error;
  if (!jsonParse(text.data(), text.size(), root, error))
  {
    DebugTrace("dataAudioCfgLoad: {}\n", jsonNarrow(error));
    return false;
  }

  const JsonValue& tracks = root[L"tracks"];
  if (!tracks.IsArray())
  {
    DebugTrace("dataAudioCfgLoad: missing \"tracks\" array\n");
    return false;
  }

  for (size_t i = 0; i < tracks.Size(); i++)
  {
    const JsonValue& track = tracks[i];

    char szFileName[100];
    jsonCopyString(szFileName, sizeof(szFileName), track[L"file"].AsString());

    int iDummyID;
    bool bLoop = track[L"loop"].AsBool(false) ? true : false;
    audio_SetTrackVals(szFileName, bLoop, &iDummyID, track[L"volume"].AsInt(), track[L"priority"].AsInt(),
                       track[L"range"].AsInt(), 0);
  }

  return true;
}

/* Load an anim file */
static bool dataAnimLoad(const char* pBuffer, uint32_t size, void** ppData)
{
  BASEANIM* psAnim;

  size;

  if ((psAnim = anim_LoadFromBuffer(pBuffer, size)) == nullptr)
    return false;

  /* copy anim for return */
  *ppData = psAnim;

  return true;
}

/* Load an anim config file (JSON) */
static bool dataAnimCfgLoad(const char* pBuffer, uint32_t size, void** ppData)
{
  *ppData = nullptr;

  std::wstring text = jsonWiden(pBuffer, size);
  JsonValue root;
  std::wstring error;
  if (!jsonParse(text.data(), text.size(), root, error))
  {
    DebugTrace("dataAnimCfgLoad: {}\n", jsonNarrow(error));
    return false;
  }

  const JsonValue& anims = root[L"anims"];
  if (!anims.IsArray())
  {
    DebugTrace("dataAnimCfgLoad: missing \"anims\" array\n");
    return false;
  }

  for (size_t i = 0; i < anims.Size(); i++)
  {
    const JsonValue& anim = anims[i];

    char szFileName[MAX_STR];
    jsonCopyString(szFileName, sizeof(szFileName), anim[L"file"].AsString());
    anim_SetVals(szFileName, static_cast<uint16_t>(anim[L"id"].AsInt()));
  }

  return true;
}

static void dataAnimRelease(const void* pData)
{
  anim_ReleaseAnim(static_cast<const BASEANIM*>(pData));
}

/* Load a string resource file */
static bool dataStrResLoad(const char* pBuffer, uint32_t size, void** ppData)
{
  // recreate the string resource if it was freed by a WRF release
  if (psStringRes == nullptr)
  {
    if (!stringsInitialize())
      return false;
  }

  if (!strresLoad(psStringRes, pBuffer, size))
    return false;

  *ppData = psStringRes;
  return true;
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
static bool dataScriptLoad(const char* pBuffer, uint32_t size, void** ppData)
{
  SCRIPT_CODE* psProg = nullptr;
  bool printHack = false;

  calcCheatHash(pBuffer, size,CHEAT_SCRIPT);

#ifndef NOSCRIPT
  DebugTrace("COMPILING SCRIPT ...{}\n", GetLastResourceFilename());

  if (!scriptCompile(pBuffer, size, &psProg, SCRIPTTYPE)) // see script.h
  {
    Fatal("Script {} did not compile", GetLastResourceFilename());
    return false;
  }

  if (printHack)
    cpPrintProgram(psProg);

  *ppData = psProg;
#endif
  return true;
}

// Load a script variable values file
static bool dataScriptLoadVals(const char* pBuffer, uint32_t size, void** ppData)
{
  *ppData = nullptr;

  calcCheatHash(pBuffer, size,CHEAT_SCRIPTVAL);

  // don't load anything if a saved game is being loaded
  if (saveFlag)
    return true;

  DebugTrace("Loading script data {}\n", GetLastResourceFilename());

  if (!scrvLoad(pBuffer, size))
    return false;

  *ppData = nullptr;
  return true;
}

static bool dataSaveGameLoad(char* pFile, void** ppData)
{
  if (!stageTwoInitialize())
    return false;

  if (!loadGameInit(pFile,true))
    return false;
  if (!loadGame(pFile, !KEEPOBJECTS, FREEMEM,true))
    return false;

  if (!newMapInitialize())
    return false;

  //not interested in this value
  *ppData = nullptr;
  return true;
}

// New reduced resource type ... 
// These are statically defined in data.c
// this is also defined in frameresource.c - needs moving to a .h file
struct RES_TYPE_MIN
{
  const char* aType;     // points to the string defining the type (e.g. SCRIPT) - NULL indicates end of list
  RES_BUFFERLOAD buffLoad; // routine to process the data for this type 
  RES_FREE release;        // routine to release the data (NULL indicates none)
  void* ResourceData;      // Linked list of data - set to null initially
  uint32_t HashedType;       // hashed version of aType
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
bool dataInitLoadFuncs(void)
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
      return false; // error whilst adding a buffer load
    CurrentType++;
  }

  // Now add the only file load left!
  if (!resAddFileLoad("SAVEGAME", dataSaveGameLoad, nullptr))
    return false;

  return true;
}
