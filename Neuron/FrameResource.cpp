#include "pch.h"
#include "FrameResource.h"
#include "ResLY.h"

// Local prototypes
void ResetBinaryResourceTypeCount(void);

static void ReleaseWRF(uint8_t** pBuffer);

static RES_TYPE* psResTypes = nullptr;

// check to see if RES_TYPE entry is valie
// this is a NULL check on PC (linked list)
// and a NULL name check on PSX (static array)

#define resValidType(Type) (Type)
#define resNextType(Type)  (Type->psNext)
#define resGetResDataPointer(psRes) (psRes->pData)
#define resGetResBlockID(psRes) (psRes->blockID)

/* The initial resource directory and the current resource directory */
char aResDir[FILE_MAXCHAR];
char aCurrResDir[FILE_MAXCHAR];

// the current resource block ID
static int32_t resBlockID;

// buffer to load file data into
static uint8_t* pFileBuffer = nullptr;
static int32_t fileBufferSize = 0;

void ResetResourceFile(void);

// callback to resload screen.
static RESLOAD_CALLBACK resLoadCallback = nullptr;
static RESPRELOAD_CALLBACK resPreLoadCallback = nullptr;

/* set the callback function for the res loader*/
void resSetLoadCallback(RESLOAD_CALLBACK funcToCall) { resLoadCallback = funcToCall; }

/* do the callback for the resload display function */
void resDoResLoadCallback()
{
  if (resLoadCallback)
    resLoadCallback();
}

/* Initialize the resource module */
bool resInitialize(void)
{
  ASSERT_TEXT(psResTypes == NULL, "resInitialize: resource module hasn't been shut down??");
  psResTypes = nullptr;

  resBlockID = 0;

  resLoadCallback = nullptr;
  resPreLoadCallback = nullptr;

  ResetResourceFile();

  ResetBinaryResourceTypeCount();		//Reset the binary types

  return true;
}

/* Shutdown the resource module */
void resShutDown(void)
{
  if (psResTypes != nullptr)
  {
    DebugTrace("resShutDown: warning resources still allocated");
    resReleaseAll();
  }
}

// set the base resource directory
void resSetBaseDir(char* pResDir) { strncpy(aResDir, pResDir, FILE_MAXCHAR - 1); }

/* Parse the res file */
bool resLoad(const char* pResFile, int32_t blockID, uint8_t* pLoadBuffer, int32_t bufferSize)
{
  uint8_t* pBuffer;
  uint32_t size;

  strcpy(aCurrResDir, aResDir);

  // Note the buffer for file data
  pFileBuffer = pLoadBuffer;
  fileBufferSize = bufferSize;
  // Note the block id number
  resBlockID = blockID;

  // Load the RES file
  if (!LoadWRF(pResFile, &pBuffer, &size))
    return false;

  // and parse it
  resSetInputBuffer(pBuffer, size);
  if (res_parse() != 0)
    return false;

  ReleaseWRF(&pBuffer);

  return true;
}


/* Allocate a RES_TYPE structure */
static bool resAlloc(const char* pType, RES_TYPE** ppsFunc)
{
  RES_TYPE* psT;

#ifdef _DEBUG
  // Check for a duplicate type
  for (psT = psResTypes; psT; psT = psT->psNext)
    ASSERT_TEXT(strcmp(psT->aType, pType) != 0, "resAlloc: Duplicate function for type: %s", pType);
#endif

  // Allocate the memory
  psT = static_cast<RES_TYPE*>(malloc(sizeof(RES_TYPE)));
  if (!psT)
  {
    Fatal("resAlloc: Out of memory");
  }

  // setup the structure
  strncpy(psT->aType, pType, RESTYPE_MAXCHAR - 1);
  psT->aType[RESTYPE_MAXCHAR - 1] = 0;

  psT->HashedType = HashString(psT->aType);		// store a hased version for super speed !

  psT->psRes = nullptr;

  *ppsFunc = psT;

  return true;
}


/* Add a buffer load function for a file type */
bool resAddBufferLoad(const char* pType, RES_BUFFERLOAD buffLoad, RES_FREE release)
{
  RES_TYPE* psT;

  if (!resAlloc(pType, &psT))
    return false;

  psT->buffLoad = buffLoad;
  psT->fileLoad = nullptr;
  psT->release = release;

  psT->psNext = psResTypes;
  psResTypes = psT;

  return true;
}

/* Add a file name load function for a file type */
bool resAddFileLoad(const char* pType, RES_FILELOAD fileLoad, RES_FREE release)
{
  RES_TYPE* psT;

  if (!resAlloc(pType, &psT))
    return false;

  psT->buffLoad = nullptr;
  psT->fileLoad = fileLoad;
  psT->release = release;

  psT->psNext = psResTypes;
  psResTypes = psT;

  return true;
}


// Make a string lower case
void resToLower(char* pStr)
{
  while (*pStr != 0)
  {
    if (isupper(*pStr))
      *pStr = static_cast<char>(*pStr - static_cast<char>('A' - 'a'));
    pStr += 1;
  }
}

static char LastResourceFilename[FILE_MAXCHAR];

// Returns the filename of the last resource file loaded
char* GetLastResourceFilename(void) { return (LastResourceFilename); }

// Set the resource name of the last resource file loaded
void SetLastResourceFilename(const char* pName)
{
  strncpy(LastResourceFilename, pName, FILE_MAXCHAR - 1);
  LastResourceFilename[FILE_MAXCHAR - 1] = 0;
}

static uint32_t LastHashName;

// Returns the filename of the last resource file loaded
uint32_t GetLastHashName(void) { return (LastHashName); }

// Set the resource name of the last resource file loaded
void SetLastHashName(uint32_t HashName) { LastHashName = HashName; }

// load a file from disk into a fixed memory buffer
bool resLoadFromDisk(char* pFileName, uint8_t** ppBuffer, uint32_t* pSize)
{
  DWORD bytesRead;

  *ppBuffer = pFileBuffer;

  // try and open the file
  std::string fullname = to_string(FileSys::GetHomeDirectory()) + pFileName;
  HANDLE hFile = CreateFileA(fullname.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
  if (hFile == INVALID_HANDLE_VALUE)
  {
    Fatal("Couldn't open {}\n{}", pFileName, winErrorToString(GetLastError()));
  }

  // get the size of the file
  *pSize = GetFileSize(hFile, nullptr);
  if (*pSize >= static_cast<uint32_t>(fileBufferSize))
  {
    Fatal("file too big !!:{} size {}n", pFileName, *pSize);
  }

  // load the file into the buffer
  bool retVal = ReadFile(hFile, pFileBuffer, *pSize, &bytesRead, nullptr);
  if (!retVal || *pSize != bytesRead)
  {
    Fatal("Couldn't read data from {}\n{}", pFileName, winErrorToString(GetLastError()));
  }
  pFileBuffer[*pSize] = 0;

  retVal = CloseHandle(hFile);
  if (!retVal)
  {
    Fatal("Couldn't close {}\n{}", pFileName, winErrorToString(GetLastError()));
  }

  return true;
}

// Structure for each file currently in use in the resource  ... probably only going to be one ... but we will handle upto MAXLOADEDRESOURCE
struct RESOURCEFILE
{
  uint8_t* pBuffer;	// a pointer to the data
  uint32_t size;	// number of bytes
  uint8_t type;	// what type of resource is it
};

#define RESFILETYPE_EMPTY (0)			// empty entry
#define RESFILETYPE_PC_SBL (1)			// Johns SBL stuff
#define RESFILETYPE_LOADED (2)			// Loaded from a file (!)

#define MAXLOADEDRESOURCES (6)
static RESOURCEFILE LoadedResourceFiles[MAXLOADEDRESOURCES];

// Clear out the resource list ... needs to be called during init.
void ResetResourceFile(void)
{
  for (uint16_t i = 0; i < MAXLOADEDRESOURCES; i++)
    LoadedResourceFiles[i].type = RESFILETYPE_EMPTY;
}

// Returns an empty resource entry or -1 if none exsist
int32_t FindEmptyResourceFile(void)
{
  for (uint16_t i = 0; i < MAXLOADEDRESOURCES; i++)
    if (LoadedResourceFiles[i].type == RESFILETYPE_EMPTY)
      return (i);
  return (-1);			// ERROR
}

// Get a resource data file ... either loads it or just returns a pointer
bool RetreiveResourceFile(char* ResourceName, RESOURCEFILE** NewResource)
{
  uint32_t size;
  uint8_t* pBuffer;

  int32_t ResID = FindEmptyResourceFile();
  if (ResID == -1)
    return (false);		// all resource files are full

  RESOURCEFILE* ResData = &LoadedResourceFiles[ResID];
  *NewResource = ResData;


  if (pFileBuffer && resLoadFromDisk(ResourceName, &pBuffer, &size))
  {
    ResData->type = RESFILETYPE_PC_SBL;
    ResData->size = size;
    ResData->pBuffer = pBuffer;
    return (true);
  }


  // This is needed for files that do not fit in the WDG cache ... (VAB file for example)
  if (!loadFile(ResourceName, &pBuffer, &size))
    return false;

  ResData->type = RESFILETYPE_LOADED;
  ResData->size = size;
  ResData->pBuffer = pBuffer;
  return (true);
}

// Free up the file depending on what type it is
void FreeResourceFile(RESOURCEFILE* OldResource)
{
  switch (OldResource->type)
  {
    case RESFILETYPE_LOADED: free(OldResource->pBuffer);

      break;
  }

  // Remove from the list
  OldResource->type = RESFILETYPE_EMPTY;
}

/*
	Some routines to handle the loading of binary format files
	- any type of file that is added to the list using AddBinaResourceType() will be presummed to be
	binary, and will be loaded from the directory called "olddirectoryname.bin"

	- This is currently only used for files of type IMD on the PSX (when ADD_PIEBINDIR is defined)

*/

#define MAXBINTYPENAME (6)	// Max number of letters that the type of name can be binary (i.e. SCRIPT = 6)
#define MAXBINTYPES (4)		// only four different types supported
char BinaryTypeNames[MAXBINTYPES][MAXBINTYPENAME + 1];
uint32_t BinaryResourceTypeCount = 0;

// Clear out the table of resource types that are stored as binary
void ResetBinaryResourceTypeCount(void) { BinaryResourceTypeCount = 0; }

void resDataInit(RES_DATA* psRes, const char* DebugName, uint32_t DataIDHash, void* pData, uint32_t BlockID)
{

  psRes->pData = pData;
  psRes->blockID = resBlockID;

  psRes->HashedID = DataIDHash;

#ifdef _DEBUG
  strcpy(psRes->aID, DebugName);
  psRes->usage = 0;
#endif
}

#ifndef FINALBUILD		// dont want this in final psx version

/* Call the load function for a file */
bool resLoadFile(const char* pType, char* pFile)
{
  RES_TYPE* psT;
  void* pData;
  RES_DATA* psRes;
  char aFileName[FILE_MAXCHAR];

  bool loadresource = true;
  if (resPreLoadCallback)
    loadresource = resPreLoadCallback(pType, pFile, aCurrResDir);

  if (loadresource == true)
  {
    uint32_t HashedType = HashString(pType);

    for (psT = psResTypes; resValidType(psT); psT = resNextType(psT))
      if (psT->HashedType == HashedType)
        break;

    if (psT == nullptr)
    {
      Fatal("resLoadFile: Unknown type: {}", pType);
      return false;
    }

    uint32_t HashedName = HashStringIgnoreCase(pFile);
    for (psRes = psT->psRes; psRes; psRes = psRes->psNext)
      if (psRes->HashedID == HashedName)
      {
        DebugTrace("resLoadFile: Duplicate file name: {} (hash {:x}) for type {}", pFile, HashedName, psT->aType);

        // assume that they are actually both the same and silently fail
        // lovely little hack to allow some files to be loaded from disk (believe it or not!).
        return true;
      }

    // Create the file name
    if (strlen(aCurrResDir) + strlen(pFile) + 1 >= FILE_MAXCHAR)
    {
      Fatal("resLoadFile: Filename too long!!\n{}{}", aCurrResDir, pFile);
    }
    strcpy(aFileName, aCurrResDir);

    // Check to see if it's a type of file that is stored as BINARY , if it is then add .bin to the directory name
    for (uint32_t BinaryType = 0; BinaryType < BinaryResourceTypeCount; BinaryType++)
      if (strcmp(pType, BinaryTypeNames[BinaryType]) == 0)
      {
        aFileName[strlen(aFileName) - 1] = 0;	// shorten string by 1 character to remove slash
        strcat(aFileName, ".BIN\\");			// add the binary directory extension		
        break;								// exit out of the loop
      }

    strcat(aFileName, pFile);

    // IMD meshes are stored as CMO on disk now (the .pie files are gone). The
    // resource stays keyed by its .pie name so stat/script lookups via
    // resGetData("IMD", "foo.pie") still resolve, but the bytes are read from
    // the matching .cmo. dataIMDBufferLoad ignores these bytes and loads the
    // GPU model by the derived .cmo path; this read just needs to find a file
    // that exists.
    if (strcmp(pType, "IMD") == 0)
    {
      const size_t fnLen = strlen(aFileName);
      if (fnLen >= 4 && _stricmp(aFileName + fnLen - 4, ".pie") == 0)
        strcpy(aFileName + fnLen - 4, ".cmo");
    }

    strcpy(LastResourceFilename, pFile);	// Save the filename in case any routines need it
    resToLower(LastResourceFilename);
    SetLastHashName(HashStringIgnoreCase(LastResourceFilename));

    // load the resource
    if (psT->buffLoad)
    {
      RESOURCEFILE* Resource;

      bool Result = RetreiveResourceFile(aFileName, &Resource);
      if (Result == false)
      {
        Fatal("resLoadFile: Unable to retreive resource - {}", aFileName);
      }

      // Now process the buffer data
      if (!psT->buffLoad((const char*)Resource->pBuffer, Resource->size, &pData))
        return false;

      FreeResourceFile(Resource);

      resDoResLoadCallback();		// do callback.
    }
#ifdef NORESHASH //_WIN32
		else if (psT->fileLoad)
		{
			if (!psT->fileLoad(aFileName, &pData))
			{
				return false;
			}
		}
#endif
    else
    {
      Fatal("resLoadFile:  No load functions for this type ({})\n", pType);
      return false;
    }

    // Set up the resource structure if there is something to store
    if (pData != nullptr)
    {
      psRes = static_cast<RES_DATA*>(malloc(sizeof(RES_DATA)));
      if (!psRes)
      {
        Fatal("resLoadFile: Out of memory");
      }

      // LastResourceFilename may have been changed (e.g. by TEXPAGE loading)
      resDataInit(psRes, LastResourceFilename, HashStringIgnoreCase(LastResourceFilename), pData, resBlockID);

      // Add the resource to the list
      psRes->psNext = psT->psRes;
      psT->psRes = psRes;
    }
  }
  return true;
}
#endif	// ifndef FINALBUILD

/* Return the resource for a type and hashedname */
void* resGetDataFromHash(const char* pType, uint32_t HashedID)
{
  RES_TYPE* psT;
  RES_DATA* psRes;
  // Find the correct type

  uint32_t HashedType = HashString(pType);	// la da la

  for (psT = psResTypes; resValidType(psT); psT = resNextType(psT))
    if (psT->HashedType == HashedType)
      break;
  if (psT == nullptr)
  {
    Fatal("resGetData: Unknown type: %s", pType);
  }

  for (psRes = psT->psRes; psRes; psRes = psRes->psNext)
    if (psRes->HashedID == HashedID)
      /* We found it */
      break;

  if (psRes == nullptr)
  {
    Fatal("resGetDataFromHash: Unknown ID:");
  }

#ifdef _DEBUG
  psRes->usage += 1;
#endif

  return resGetResDataPointer(psRes);
}

/* Return the resource for a type and ID */
void* resGetData(const char* pType, const char* pID)
{
  RES_TYPE* psT;
  RES_DATA* psRes;
  // Find the correct type

  uint32_t HashedType = HashString(pType);	// la da la

  for (psT = psResTypes; resValidType(psT); psT = resNextType(psT))
    if (psT->HashedType == HashedType)
      break;
  if (psT == nullptr)
  {
    Fatal("resGetData: Unknown type: %s", pType);
  }

  uint32_t HashedID = HashStringIgnoreCase(pID);
  for (psRes = psT->psRes; psRes; psRes = psRes->psNext)
    if (psRes->HashedID == HashedID)
      /* We found it */
      break;

  if (psRes == nullptr)
  {
    Fatal("resGetData: Unknown ID: %s", pID);
    return nullptr;
  }

#ifdef _DEBUG
  psRes->usage += 1;
#endif

  return resGetResDataPointer(psRes);
}

bool resGetHashfromData(const char* pType, void* pData, uint32_t* pHash)
{
  RES_TYPE* psT;
  RES_DATA* psRes;

  // Find the correct type
  uint32_t HashedType = HashString(pType);

  for (psT = psResTypes; resValidType(psT); psT = resNextType(psT))
    if (psT->HashedType == HashedType)
      break;

  if (psT == nullptr)
  {
    Fatal("resGetHashfromData: Unknown type: 0x{:x}", HashedType);
  }

  // Find the resource
  for (psRes = psT->psRes; psRes; psRes = psRes->psNext)
    if (resGetResDataPointer(psRes) == pData)
      break;

  if (psRes == nullptr)
  {
    Fatal("resGetHashfromData:: couldn't find data for type 0x{:x}\n", HashedType);
  }

  *pHash = psRes->HashedID;

  return true;
}

/* Simply returns true if a resource is present */
bool resPresent(const char* pType, const char* pID)
{
  RES_TYPE* psT;
  RES_DATA* psRes;

  // Find the correct type
  uint32_t HashedType = HashString(pType);

  for (psT = psResTypes; resValidType(psT); psT = resNextType(psT))
    if (psT->HashedType == HashedType)
      break;

  /* Bow out if unrecognised type */
  if (psT == nullptr)
    return false;

  uint32_t HashedID = HashStringIgnoreCase(pID);
  for (psRes = psT->psRes; psRes; psRes = psRes->psNext)
    if (psRes->HashedID == HashedID)
      /* We found it */
      break;

  /* Did we find it? */
  if (psRes != nullptr)
    return (true);

  return (false);
}

/* Release all the resources currently loaded and the resource load functions */
void resReleaseAll(void)
{
  RES_TYPE* psNT;
  RES_DATA* psNRes;

  for (RES_TYPE* psT = psResTypes; resValidType(psT); psT = psNT)
  {
    for (RES_DATA* psRes = psT->psRes; psRes; psRes = psNRes)
    {
#ifdef _DEBUG
      if (psRes->usage == 0)
      {
        DebugTrace("{} resource: {}(%04x) not used\n", psT->aType, psRes->aID, psRes->HashedID);
      }
#endif
      if (psT->release != nullptr)
        psT->release(resGetResDataPointer(psRes));
      else
        ASSERT_TEXT(false,"resReleaseAll: NULL release function");
      psNRes = psRes->psNext;
      free(psRes);
    }
    psNT = resNextType(psT);
    free(psT);
  }

  psResTypes = nullptr;
}

// release the data for a particular block ID
void resReleaseBlockData(int32_t blockID)
{
  RES_TYPE* psNT;
  RES_DATA* psNRes;

  for (RES_TYPE* psT = psResTypes; resValidType(psT); psT = psNT)
  {
    RES_DATA* psPRes = nullptr;
    for (RES_DATA* psRes = psT->psRes; psRes; psRes = psNRes)
    {
      ASSERT_TEXT(psRes != NULL,"resReleaseBlockData: null pointer passed into loop");

      if (resGetResBlockID(psRes) == blockID)
      {
#ifdef _DEBUG
        if (psRes->usage == 0)
        {
          DebugTrace("{} resource: {:x} not used\n", psT->aType, psRes->HashedID);
        }
#endif
        if (psT->release != nullptr)
          psT->release(resGetResDataPointer(psRes));
        else
          ASSERT_TEXT(false,"resReleaseAllData: NULL release function");

        psNRes = psRes->psNext;
        free(psRes);

        if (psPRes == nullptr)
          psT->psRes = psNRes;
        else
          psPRes->psNext = psNRes;
      }
      else
      {
        psPRes = psRes;
        psNRes = psRes->psNext;
      }
    }
    psNT = resNextType(psT);
    ASSERT_TEXT(psNT != (RES_TYPE *)0xdddddddd,"resReleaseBlockData: next data (next pointer) already freed");
  }
}

/* Release all the resources currently loaded but keep the resource load functions */
void resReleaseAllData(void)
{
  RES_TYPE* psNT;
  RES_DATA* psNRes;

  for (RES_TYPE* psT = psResTypes; resValidType(psT); psT = psNT)
  {
    for (RES_DATA* psRes = psT->psRes; psRes; psRes = psNRes)
    {
#ifdef _DEBUG
      if (psRes->usage == 0)
      {
        DebugTrace("{} resource: {:x} not used\n", psT->aType, psRes->HashedID);
      }
#endif

      if (psT->release != nullptr)
        psT->release(resGetResDataPointer(psRes));
      else
        ASSERT_TEXT(false,"resReleaseAllData: NULL release function");

      psNRes = psRes->psNext;
      free(psRes);
    }
    psT->psRes = nullptr;
    psNT = resNextType(psT);
  }
}

#ifndef FINALBUILD	// don't allow wrfs in final build

bool LoadWRF(const char* pResFile, uint8_t** pBuffer, uint32_t* size)
{
  return (loadFile2(pResFile, pBuffer, size,true));		// on the PC (and now the PSX) we just allocate the memory 
}

static void ReleaseWRF(uint8_t** pBuffer)
{
  // now free up the memory for the .wrf file
  free(*pBuffer);
}

#endif

void SetLastResourceHash(const char* fname) { HashStringIgnoreCase(fname); }
