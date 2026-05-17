#include "pch.h"
#include "StrRes.h"
#include "Json.h"
#include "LegacyDebug.h"

/* Store a string under its identifier, allocating a new id when the
 * identifier has not been seen before. Identifiers registered as fixed IDs
 * already have an index, so their text simply fills the reserved slot.
 */
static void strresStoreString(STR_RES* psRes, const std::string& id, const std::string& str)
{
  uint32_t index;

  auto it = psRes->idToIndex.find(id);
  if (it != psRes->idToIndex.end())
  {
    index = it->second;
  }
  else
  {
    index = psRes->nextID;
    psRes->idToIndex.emplace(id, index);
    psRes->nextID += 1;
  }

  if (index >= psRes->strings.size())
    psRes->strings.resize(index + 1);
  psRes->strings[index] = str;
}

/* Initialize the string system */
bool strresCreate(STR_RES** ppsRes, [[maybe_unused]] uint32_t init, [[maybe_unused]] uint32_t ext)
{
  STR_RES* psRes = new STR_RES();
  psRes->nextID = 0;
  *ppsRes = psRes;

  return true;
}

/* Release the id strings, but not the strings themselves,
 * (they can be accessed only by id number).
 */
void strresReleaseIDStrings(STR_RES* psRes) { psRes->idToIndex.clear(); }

/* Shutdown the string system */
void strresDestroy(STR_RES* psRes) { delete psRes; }

/* Load a list of fixed string ID's - this registers the identifiers only,
 * the text for each is filled in later by strresLoad.
 */
bool strresLoadFixedID(STR_RES* psRes, STR_ID* psID, uint32_t numID)
{
  for (uint32_t i = 0; i < numID; i++)
  {
    ASSERT_TEXT(psID->id == psRes->nextID, "strresLoadFixedID: id out of sequence");

    psRes->idToIndex.emplace(psID->pIDStr, psID->id);
    psRes->nextID += 1;

    psID += 1;
  }

  if (psRes->strings.size() < psRes->nextID)
    psRes->strings.resize(psRes->nextID);

  return true;
}

/* Return the ID number for an ID string */
bool strresGetIDNum(STR_RES* psRes, const char* pIDStr, uint32_t* pIDNum)
{
  auto it = psRes->idToIndex.find(pIDStr);
  if (it == psRes->idToIndex.end())
  {
    *pIDNum = 0;
    return false;
  }

  *pIDNum = it->second;
  return true;
}

/* Return the stored ID string that matches the string passed in */
bool strresGetIDString(STR_RES* psRes, char* pIDStr, char** ppStoredID)
{
  auto it = psRes->idToIndex.find(pIDStr);
  if (it == psRes->idToIndex.end())
  {
    *ppStoredID = nullptr;
    return false;
  }

  *ppStoredID = const_cast<char*>(it->first.c_str());
  return true;
}

/* Get the string from an ID number */
char* strresGetString(STR_RES* psRes, uint32_t id)
{
  if (id < psRes->strings.size())
    return const_cast<char*>(psRes->strings[id].c_str());

  Fatal("strresGetString: String id {} not found", id);

  // Return the default string
  return const_cast<char*>(psRes->strings[0].c_str());
}

/* Load a string resource file - a flat JSON object of identifier -> text */
bool strresLoad(STR_RES* psRes, const char* pData, uint32_t size)
{
  std::wstring text = jsonWiden(pData, size);
  JsonValue root;
  std::wstring error;
  if (!jsonParse(text.data(), text.size(), root, error))
  {
    Fatal("strresLoad: JSON parse error: {}", jsonNarrow(error));
    return false;
  }

  if (!root.IsObject())
  {
    Fatal("strresLoad: expected a JSON object of string resources");
    return false;
  }

  for (const auto& member : root.Members())
  {
    if (!member.second.IsString())
    {
      Fatal("strresLoad: value for '{}' is not a string", jsonNarrow(member.first));
      return false;
    }

    strresStoreString(psRes, jsonNarrow(member.first), jsonNarrow(member.second.AsString()));
  }

  return true;
}

/* Return the the length of a STRING */
uint32_t stringLen(const char* pStr)
{
  uint32_t count = 0;

  while (*pStr++)
    count += 1;

  return count;
}

/* Copy a STRING */
void stringCpy(char* pDest, const char* pSrc)
{
  do { *pDest++ = *pSrc; }
  while (*pSrc++);
}

/* Get the ID number for a string*/
uint32_t strresGetIDfromString(const STR_RES* psRes, const char* pString)
{
  for (uint32_t i = 0; i < psRes->strings.size(); i++)
    if (psRes->strings[i] == pString)
      return i;

  return 0;
}
