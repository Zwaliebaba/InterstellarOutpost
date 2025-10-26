#include "pch.h"
#include <windowsx.h>
#include "Netplay.h"

// note registry entries should be set by the installation routine. 
// MPlayer requires registry entries too.

// ////////////////////////////////////////////////////////////////////////
// Prototypes.
BOOL NETconnectToLobby(LPNETPLAY lpNetPlay);

// ////////////////////////////////////////////////////////////////////////
// ////////////////////////////////////////////////////////////////////////
// allow lobbies to see this application, and hence remotely launch it.
// name  = name of app
// guid  = string containing app guid eg{45543-534-45346}
// file  = file name of app
// cline = command line params when launching.
// path  = path the app resides in
// cdir  = directory to set as current dir, once lauched.

// ////////////////////////////////////////////////////////////////////////
// connect to a given lobby.
// returns FALSE if not lobbied!
BOOL NETconnectToLobby(LPNETPLAY lpNetPlay)
{
  LPDIRECTPLAY2A lpDirectPlay2A = nullptr;
  LPDIRECTPLAY4A lpDirectPlay4A = nullptr;
  LPDIRECTPLAYLOBBYA lpDPlob = nullptr;
  LPDPLCONNECTION lpConnSettings = nullptr;
  DPID dpidPlayer;
  DWORD dwSize;
  HRESULT hr;

  hr = DirectPlayLobbyCreate(nullptr, &lpDPlob, nullptr, nullptr, 0);						//create lobby interface
  if FAILED(hr)
  {
    DBPRINTF(("NETPLAY:no lobby device\n"));
    goto FAILURE;
  }
  hr = IDirectPlayLobby_GetConnectionSettings(lpDPlob, 0, NULL, &dwSize);			// get settings size

  if (hr == DPERR_NOTLOBBIED)								// not lobbied!!!
  {
    NetPlay.bLobbyLaunched = FALSE;
    if (lpDPlob)
      IDirectPlayLobby_Release(lpDPlob);				// free stuff
    return FALSE;
  }

  NetPlay.bLobbyLaunched = TRUE;					// we were lobby launched. 

  if (DPERR_BUFFERTOOSMALL != hr)
  {
    DBPRINTF(("NETPLAY:buf to small\n"));
    goto FAILURE;
  }

  lpConnSettings = static_cast<LPDPLCONNECTION>(GlobalAllocPtr(GHND, dwSize));				// allocate memory for connection settings
  if (nullptr == lpConnSettings)
  {
    hr = DPERR_OUTOFMEMORY;
    DBPRINTF(("NETPLAY:out of mem\n"));
    goto FAILURE;
  }

  hr = IDirectPlayLobby_GetConnectionSettings(lpDPlob, 0, lpConnSettings, &dwSize);// get the connection settings
  if FAILED(hr)
  {
    DBPRINTF(("NETPLAY:didnt get settings\n"));
    goto FAILURE;
  }

#ifdef USE_DIRECTPLAY_PROTOCOL
   	lpConnSettings->lpSessionDesc->dwFlags	= DPSESSION_MIGRATEHOST | DPSESSION_KEEPALIVE | DPSESSION_DIRECTPLAYPROTOCOL ;
#else
  lpConnSettings->lpSessionDesc->dwFlags = DPSESSION_MIGRATEHOST | DPSESSION_KEEPALIVE;
#endif

  lpConnSettings->lpSessionDesc->dwMaxPlayers = MaxNumberOfPlayers;

  hr = IDirectPlayLobby_SetConnectionSettings(lpDPlob, 0, 0, lpConnSettings);		// store the updated  settings
  if FAILED(hr)
  {
    DBPRINTF(("NETPLAY:didnt set settings\n"));
    goto FAILURE;
  }
  hr = IDirectPlayLobby_Connect(lpDPlob, 0, &lpDirectPlay2A, NULL);				// connect. returns IDirectPlay2A interface
  if FAILED(hr)
  {
    DBPRINTF(("NETPLAY:didnt connect\n"));
    goto FAILURE;
  }
  hr = IDirectPlay2_QueryInterface(lpDirectPlay2A, IID_IDirectPlay4A, (LPVOID *) &lpDirectPlay4A);// Obtain IDirectPlay4A interface
  if FAILED(hr)
  {
    DBPRINTF(("NETPLAY:didnt query\n"));
    goto FAILURE;
  }
  hr = IDirectPlayX_CreatePlayer(lpDirectPlay4A, &dpidPlayer,						// create a player
                                 lpConnSettings->lpPlayerName, lpNetPlay->hPlayerEvent, NULL, 0, 0);
  if FAILED(hr)
  {
    DBPRINTF(("NETPLAY:didnt create player\n"));
    goto FAILURE;
  }
  lpNetPlay->lpDirectPlay4A = lpDirectPlay4A;										// setup connection info
  glpDP = lpDirectPlay4A;														// Store DPLAY interface
  glpDPL = lpDPlob;																// store the lobby.

  lpNetPlay->dpidPlayer = dpidPlayer;
  if (lpConnSettings->dwFlags & DPLCONNECTION_CREATESESSION)
    lpNetPlay->bHost = TRUE;
  else
    lpNetPlay->bHost = FALSE;

  lpDirectPlay4A = nullptr;			// set to NULL here so won't release below
  lpDPlob = nullptr;
  goto SUCCESS;

FAILURE: DBPRINTF(("NETPLAY:lobby connect failed\n"));
  if (lpDirectPlay2A)
    IDirectPlay2_Release(lpDirectPlay2A);
  if (lpDirectPlay4A)
    IDirectPlayX_Release(lpDirectPlay4A);
  if (lpDPlob)
    IDirectPlayLobby_Release(lpDPlob);
  if (lpConnSettings)
    GlobalFreePtr(lpConnSettings);
  return FALSE;
SUCCESS: if (lpDirectPlay2A)
    IDirectPlay2_Release(lpDirectPlay2A);
  if (lpDirectPlay4A)
    IDirectPlayX_Release(lpDirectPlay4A);
  if (lpDPlob)
    IDirectPlayLobby_Release(lpDPlob);
  if (lpConnSettings)
    GlobalFreePtr(lpConnSettings);

  return (TRUE);
}
