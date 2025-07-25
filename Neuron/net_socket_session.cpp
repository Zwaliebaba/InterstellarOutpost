#include "pch.h"
#include "net_socket_session.h"
#include "net_lib.h"
#include "net_socket_listener.h"

NetSocketSession::NetSocketSession(NetSocketListener& _l, const char* _host, unsigned _port)
  : m_sockfd(_l.GetBoundSocketHandle())
{
  memset(&m_to, 0, sizeof(m_to));

  // This is the preferred thread-safe variant, but it seems to require MSVC > 6.0
  // http://msdn.microsoft.com/library/default.asp?url=/library/en-us/winsock/winsock/getaddrinfo_2.asp

  // Attempt to resolve _host (getaddrinfo is threadsafe)
  struct addrinfo hints = {}, *ai;
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_DGRAM;

  int error = getaddrinfo(_host, nullptr, &hints, &ai);

  if (error != 0)
  {
    NetDebugOut("Host address resolution failed for {} ({})\n", _host, gai_strerrorA(error));
    m_sockfd = static_cast<SOCKET>(-1);
    return;
  }

  if (ai == nullptr)
  {
    NetDebugOut("Error creating socket to {}\n", _host);
    m_sockfd = static_cast<SOCKET>(-1);
    return;
  }

  // Success, fill in the rest
  memcpy(&m_to, ai->ai_addr, sizeof(m_to));

  freeaddrinfo(ai);

  m_to.sin_family = AF_INET;
  m_to.sin_port = htons(_port);
}

NetSocketSession::NetSocketSession(NetSocketListener& _l, NetIpAddress _to)
  : m_sockfd(_l.GetBoundSocketHandle()),
    m_to(_to) {}

NetRetCode NetSocketSession::WriteData(const void* _buf, int _bufLen, int* _numActualBytes)
{
  int bytesSent = -1;

  if (static_cast<int>(m_sockfd) < 0)
  {
    NetDebugOut("NetSocketSession::WriteData invalid socket\n");
    return NetFailed;
  }

  bytesSent = sendto(m_sockfd, static_cast<const char*>(_buf), _bufLen, 0, (struct sockaddr*)&m_to, sizeof(m_to));

  if (bytesSent < 0)
  {
#if 0
		int errorCode = NetGetLastError(); 
		char ip[32];
		IpAddressToStr( m_to.sin_addr, ip );
		NetDebugOut("NetSocketSession::WriteData to %s:%d failed (%d : %s)\n", 
					ip,
					ntohs(m_to.sin_port),
					errorCode,
					strerror(errorCode));
#endif
    return NetFailed;
  }

  if (_numActualBytes != nullptr)
    *_numActualBytes = bytesSent;

  return NetOk;
}
