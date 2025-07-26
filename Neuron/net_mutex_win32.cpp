#include "pch.h"

#include "net_mutex.h"

// NetMutex

NetMutex::NetMutex()
{
  InitializeCriticalSection(&m_mutex);
  m_locked = 0;
}

NetMutex::~NetMutex()
{
  DeleteCriticalSection(&m_mutex);
  m_locked = 0;
}

bool NetMutex::TryLock()
{
  bool entered = TryEnterCriticalSection(&m_mutex);
  if (entered)
    m_locked = 1;

  return entered;
}

void NetMutex::Lock()
{
  EnterCriticalSection(&m_mutex);
  m_locked = 1;
}

void NetMutex::Unlock()
{
  LeaveCriticalSection(&m_mutex);
  m_locked = false;
}

// NetEvent

NetEvent::NetEvent() { m_event = CreateEvent(nullptr, false, false, nullptr); }

NetEvent::~NetEvent() { CloseHandle(m_event); }

void NetEvent::Signal() { SetEvent(m_event); }

bool NetEvent::Wait(float _timeToWait /* milliseconds */)
{
  DWORD waitTime;

  if (_timeToWait < 0.0)
    waitTime = INFINITE;
  else
    waitTime = _timeToWait;

  return WaitForSingleObject(m_event, waitTime) == WAIT_OBJECT_0;
}

// --- NetSemaphore

NetSemaphore::NetSemaphore(int _initialValue) { m_semaphore = CreateSemaphore(nullptr, _initialValue, MAXLONG, nullptr); }

NetSemaphore::~NetSemaphore() { CloseHandle(m_semaphore); }

void NetSemaphore::Signal() { ReleaseSemaphore(m_semaphore, 1, nullptr); }

bool NetSemaphore::Wait(float _timeToWait /* milliseconds */)
{
  DWORD waitTime;

  if (_timeToWait < 0.0)
    waitTime = INFINITE;
  else
    waitTime = _timeToWait;

  return WaitForSingleObject(m_semaphore, waitTime) == WAIT_OBJECT_0;
}
