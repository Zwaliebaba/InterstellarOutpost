#include "pch.h"
#include "DXInput.h"
#include "FrameInt.h"

// The direct input object
LPDIRECTINPUT8 psDI = nullptr;

// The direct input mouse object
LPDIRECTINPUTDEVICE8 psDIMouse = nullptr;

// Whether the mouse has been aquired
static bool DIMouseAcquired = false;

// Initial mouse scale
#define DINP_MOUSESCALE		2

// mouse coordinates
static int32_t mickeyX, mickeyY, mickeyScale;

// Initialize the DXInput system

// Aquire or release input for the mouse
bool DInpMouseAcc(uint32_t aquireType)
{
  HRESULT hr;

  if (!psDIMouse)
    return false;

  switch (aquireType)
  {
    case DINP_MOUSEACQUIRE:
      if (!DIMouseAcquired)
      {
        hr = psDIMouse->Acquire();
        if (FAILED(hr))
        {
          Fatal("DInpMouseAcc: failed to aquire mouse");
          return false;
        }
        DIMouseAcquired = true;
      }
      break;
    case DINP_MOUSERELEASE:
      if (DIMouseAcquired)
      {
        hr = psDIMouse->Unacquire();
        if (FAILED(hr))
        {
          Fatal("DInpMouseAcc: failed to unaquire mouse");
          return false;
        }
        DIMouseAcquired = false;
      }
      break;
    default:
      Fatal("DInpMouseAcc: unknown aquire type");
      return false;
  }
  return true;
}

// Get the current state of the mouse
bool DInpGetMouseState(int32_t* pX, int32_t* pY, int32_t* pButtons)
{
  HRESULT hr;
  DIMOUSESTATE sState;

  hr = psDIMouse->GetDeviceState(sizeof(DIMOUSESTATE), &sState);
  if (hr == DIERR_INPUTLOST)
  {
    DIMouseAcquired = false;
    DInpMouseAcc(DINP_MOUSEACQUIRE);
    hr = psDIMouse->GetDeviceState(sizeof(DIMOUSESTATE), &sState);
  }
  if (FAILED(hr))
  {
    Fatal("DInpGetMouseState: failed to get mouse state\n%s", DIErrorToString(hr));
    return false;
  }

  // update the mickey coords
  mickeyX += sState.lX;
  if (mickeyX < 0)
    mickeyX = 0;
  if (mickeyX >= static_cast<int32_t>(screenWidth) * mickeyScale)
    mickeyX = static_cast<int32_t>(screenWidth) * mickeyScale - 1;
  mickeyY += sState.lY;
  if (mickeyY < 0)
    mickeyY = 0;
  if (mickeyY >= static_cast<int32_t>(screenHeight) * mickeyScale)
    mickeyY = static_cast<int32_t>(screenHeight) * mickeyScale - 1;

  *pX = mickeyX / mickeyScale;
  *pY = mickeyY / mickeyScale;
  *pButtons = 0;
  if (sState.rgbButtons[0])
    *pButtons |= DINP_LMB;
  if (sState.rgbButtons[1])
    *pButtons |= DINP_MMB;
  if (sState.rgbButtons[2])
    *pButtons |= DINP_RMB;

  return true;
}

// convert a direct input error to a string
const char* DIErrorToString(HRESULT dierror)
{
  switch (dierror)
  {
    case DIERR_INPUTLOST:
      return "Access to the device has been lost.\nIt must be re-acquired.";
      break;
    case DIERR_INVALIDPARAM:
      return "An invalid parameter was passed to the returning function,\n"
        "or the object was not in a state that admitted the function\n" "to be called.";
      break;
    case DIERR_NOTACQUIRED:
      return "The operation cannot be performed unless the device is acquired.";
      break;
    case DIERR_NOTINITIALIZED:
      return "This object has not been initialized";
      break;
    case E_PENDING:
      return "The data necessary to complete this operation is not yet available.";
      break;
    default:
      return "Direct Input error";
      break;
  }
}
