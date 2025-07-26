#include "pch.h"

#include "net_thread.h"

NetRetCode NetStartThread(NetThreadFunc functionPtr, void* arg)
{
  NetRetCode retVal = NetOk;
  DWORD dwID = 0;

  if (CreateThread(nullptr, NULL, functionPtr, arg, NULL, &dwID) == nullptr)
  {
    NetDebugOut("Thread creation failed");
    retVal = NetFailed;
  }

  return retVal;
}

NetThreadId NetGetCurrentThreadId() { return GetCurrentThreadId(); }
