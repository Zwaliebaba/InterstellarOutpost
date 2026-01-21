/*
 * Dderror.cpp
 *
 * DirectX 9 Error String Helper
 * Converts HRESULT error codes to human-readable strings
 */
#include "pch.h"
#include "dderror.h"

const char* DDErrorToString(HRESULT error)
{
  switch (error)
  {
    case D3D_OK:
      return "No error.";
    case D3DERR_WRONGTEXTUREFORMAT:
      return "Wrong texture format.";
    case D3DERR_UNSUPPORTEDCOLOROPERATION:
      return "Unsupported color operation.";
    case D3DERR_UNSUPPORTEDCOLORARG:
      return "Unsupported color argument.";
    case D3DERR_UNSUPPORTEDALPHAOPERATION:
      return "Unsupported alpha operation.";
    case D3DERR_UNSUPPORTEDALPHAARG:
      return "Unsupported alpha argument.";
    case D3DERR_TOOMANYOPERATIONS:
      return "Too many operations.";
    case D3DERR_CONFLICTINGTEXTUREFILTER:
      return "Conflicting texture filter.";
    case D3DERR_UNSUPPORTEDFACTORVALUE:
      return "Unsupported factor value.";
    case D3DERR_CONFLICTINGRENDERSTATE:
      return "Conflicting render state.";
    case D3DERR_UNSUPPORTEDTEXTUREFILTER:
      return "Unsupported texture filter.";
    case D3DERR_CONFLICTINGTEXTUREPALETTE:
      return "Conflicting texture palette.";
    case D3DERR_DRIVERINTERNALERROR:
      return "Driver internal error.";
    case D3DERR_NOTFOUND:
      return "Not found.";
    case D3DERR_MOREDATA:
      return "More data.";
    case D3DERR_DEVICELOST:
      return "Device lost.";
    case D3DERR_DEVICENOTRESET:
      return "Device not reset.";
    case D3DERR_NOTAVAILABLE:
      return "Not available.";
    case D3DERR_OUTOFVIDEOMEMORY:
      return "Out of video memory.";
    case D3DERR_INVALIDDEVICE:
      return "Invalid device.";
    case D3DERR_INVALIDCALL:
      return "Invalid call.";
    case D3DERR_DRIVERINVALIDCALL:
      return "Driver invalid call.";
    case D3DERR_WASSTILLDRAWING:
      return "Was still drawing.";
    case E_OUTOFMEMORY:
      return "Out of memory.";
    case E_INVALIDARG:
      return "Invalid argument.";
    case E_FAIL:
      return "General failure.";
    default:
      return "Unknown error.";
  }
}

/*
 * D3D9ErrorToString
 *
 * More detailed DX9 error conversion using DXGetErrorString if available
 */
const char* D3D9ErrorToString(HRESULT error)
{
  /* Use DXGetErrorString9 if we want more detailed messages */
  /* For now, use our simple lookup */
  return DDErrorToString(error);
}
