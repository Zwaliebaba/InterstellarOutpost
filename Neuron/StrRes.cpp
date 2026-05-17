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
  UDWORD index;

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
BOOL strresCreate(STR_RES** ppsRes, [[maybe_unused]] UDWORD init, [[maybe_unused]] UDWORD ext)
{
  STR_RES* psRes = new STR_RES();
  psRes->nextID = 0;
  *ppsRes = psRes;

  return TRUE;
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
BOOL strresLoadFixedID(STR_RES* psRes, STR_ID* psID, UDWORD numID)
{
  for (UDWORD i = 0; i < numID; i++)
  {
    ASSERT_TEXT(psID->id == psRes->nextID, "strresLoadFixedID: id out of sequence");

    psRes->idToIndex.emplace(psID->pIDStr, psID->id);
    psRes->nextID += 1;

    psID += 1;
  }

  if (psRes->strings.size() < psRes->nextID)
    psRes->strings.resize(psRes->nextID);

  return TRUE;
}

/* Return the ID number for an ID string */
BOOL strresGetIDNum(STR_RES* psRes, const char* pIDStr, UDWORD* pIDNum)
{
  auto it = psRes->idToIndex.find(pIDStr);
  if (it == psRes->idToIndex.end())
  {
    *pIDNum = 0;
    return FALSE;
  }

  *pIDNum = it->second;
  return TRUE;
}

/* Return the stored ID string that matches the string passed in */
BOOL strresGetIDString(STR_RES* psRes, char* pIDStr, char** ppStoredID)
{
  auto it = psRes->idToIndex.find(pIDStr);
  if (it == psRes->idToIndex.end())
  {
    *ppStoredID = nullptr;
    return FALSE;
  }

  *ppStoredID = const_cast<char*>(it->first.c_str());
  return TRUE;
}

/* Get the string from an ID number */
char* strresGetString(STR_RES* psRes, UDWORD id)
{
  if (id < psRes->strings.size())
    return const_cast<char*>(psRes->strings[id].c_str());

  Fatal("strresGetString: String id {} not found", id);

  // Return the default string
  return const_cast<char*>(psRes->strings[0].c_str());
}

/* Load a string resource file - a flat JSON object of identifier -> text */
BOOL strresLoad(STR_RES* psRes, const char* pData, UDWORD size)
{
  std::wstring text = jsonWiden(pData, size);
  JsonValue root;
  std::wstring error;
  if (!jsonParse(text.data(), text.size(), root, error))
  {
    Fatal("strresLoad: JSON parse error: {}", jsonNarrow(error));
    return FALSE;
  }

  if (!root.IsObject())
  {
    Fatal("strresLoad: expected a JSON object of string resources");
    return FALSE;
  }

  for (const auto& member : root.Members())
  {
    if (!member.second.IsString())
    {
      Fatal("strresLoad: value for '{}' is not a string", jsonNarrow(member.first));
      return FALSE;
    }

    strresStoreString(psRes, jsonNarrow(member.first), jsonNarrow(member.second.AsString()));
  }

  return TRUE;
}

/* Return the the length of a STRING */
UDWORD stringLen(const char* pStr)
{
  UDWORD count = 0;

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
UDWORD strresGetIDfromString(const STR_RES* psRes, const char* pString)
{
  for (UDWORD i = 0; i < psRes->strings.size(); i++)
    if (psRes->strings[i] == pString)
      return i;

  return 0;
}
