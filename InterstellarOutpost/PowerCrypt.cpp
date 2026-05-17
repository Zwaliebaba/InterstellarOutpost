#include "pch.h"
#include "PowerCrypt.h"
#include "Deliverance.h"
#include "GTime.h"
#include "Multiplay.h"
#include "NetPlayStub.h"
#include "Objects.h"

// how long to pause between sending cheat messages
#define PWRC_MESSAGE_PAUSE		10000

// store copies of the power value encrypted to foil cheaters
struct PWRC_STORE
{
  UDWORD key;	// xor key
  UWORD pad1;	// get of a DWORD boundary
  UWORD xorHigh;
  UWORD xorLow;
  uint8_t pad2;		// get even more off a DWORD boundary
  uint8_t aShuffle[4];
  bool valid;
  UDWORD lastSent;
};

PWRC_STORE asPCrypt[MAX_PLAYERS];

bool invalidPower[MAX_PLAYERS];

// set the current power value
void pwrcSetPlayerCryptPower(UDWORD player, UDWORD power)
{
  uint8_t* pPower;

  ASSERT_TEXT(player < MAX_PLAYERS, "pwrcSetPlayerCryptPower: invalid player number");

  asPCrypt[player].pad1 = static_cast<UWORD>(rand());
  asPCrypt[player].key = static_cast<UDWORD>(rand());
  asPCrypt[player].xorHigh = static_cast<UWORD>((power >> 16) ^ (asPCrypt[player].key >> 16));
  asPCrypt[player].xorLow = static_cast<UWORD>(power ^ asPCrypt[player].key);
  asPCrypt[player].pad2 = static_cast<uint8_t>(rand());

  pPower = (uint8_t*)&power;

  asPCrypt[player].aShuffle[0] = pPower[3];
  asPCrypt[player].aShuffle[1] = pPower[0];
  asPCrypt[player].aShuffle[2] = pPower[2];
  asPCrypt[player].aShuffle[3] = pPower[1];

  // the encrypted power is definately valid
  asPCrypt[player].valid = true;
  asPCrypt[player].lastSent = 0;
}

// get the current power value
UDWORD pwrcGetPlayerCryptPower(UDWORD player)
{
  ASSERT_TEXT(player < MAX_PLAYERS, "pwrcGetPlayerCryptPower: invalid player number");

  return 0;
}

// check the current power value
bool pwrcCheckPlayerCryptPower(UDWORD player, UDWORD power)
{
  uint8_t aPower[4];
  bool match;
  UWORD res;

  ASSERT_TEXT(player < MAX_PLAYERS, "pwrcCheckPlayerCryptPower: invalid player number");

  if (!bMultiPlayer || !NetPlay.bComms || (player != selectedPlayer))
    return true;

  match = true;

  res = static_cast<UWORD>((power >> 16) ^ (asPCrypt[player].key >> 16));
  if (res != asPCrypt[player].xorHigh)
    match = false;

  res = static_cast<UWORD>(power ^ asPCrypt[player].key);
  if (asPCrypt[player].xorLow != res)
    match = false;

  memcpy(aPower, &power, 4);
  match = match && (asPCrypt[player].aShuffle[0] == aPower[3]);
  match = match && (asPCrypt[player].aShuffle[1] == aPower[0]);
  match = match && (asPCrypt[player].aShuffle[2] == aPower[2]);
  match = match && (asPCrypt[player].aShuffle[3] == aPower[1]);

  // if the power didn't match set the flag so that messages can be sent
  if (!match)
    asPCrypt[player].valid = false;

  return match;
}

// check the valid flags and scream if the power isn't valid
void pwrcUpdate(void)
{
  SDWORD i;
  char aBuff[1024];

  if (!bMultiPlayer || !NetPlay.bComms)
    return;

  for (i = 0; i < MAX_PLAYERS; i++)
    if ((i == static_cast<SDWORD>(selectedPlayer)) && !asPCrypt[i].valid && (asPCrypt[i].lastSent + PWRC_MESSAGE_PAUSE < gameTime))
    {
      sprintf(aBuff, "WARNING %s IS CHEATING (Power Changed)", getPlayerName(i));
      sendTextMessage(aBuff, true);

      asPCrypt[i].lastSent = gameTime;
    }
}
