#include "pch.h"
#include "net_socket_listener.h"
#include "net_lib.h"
#include "net_udp_packet.h"

NetSocketListener::NetSocketListener(unsigned short port, std::string _name, std::string _interface)
  : m_sockfd(-1),
    m_binding(false),
    m_listening(false),
    m_port(port),
    m_name(std::move(_name)),
    m_interface(std::move(_interface)),
    m_mutex(new NetMutex) {}

NetSocketListener::~NetSocketListener()
{
  NetCloseSocket(m_sockfd);
  delete m_mutex;
}

NetSocketHandle NetSocketListener::GetBoundSocketHandle()
{
  if (Bind() == NetOk)
    return m_sockfd;
  return -1;
}

int NetSocketListener::GetPort() const { return m_port; }

NetRetCode NetSocketListener::Bind()
{
  NetLockMutex lock(*m_mutex);

  if (static_cast<int>(m_sockfd) >= 0)
    return NetOk;

  if ((m_sockfd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP)) < 0)
    return NetFailed;

  // We are starting the binding process (should really get this atomically)
  // The whole point of m_binding and m_listening are flags which can be set
  // from another thread to help the socket close down gracefully.
  m_binding = true;

  // Set up the server address
  NetIpAddress servaddr = {};

  servaddr.sin_family = AF_INET;
  servaddr.sin_port = htons(m_port);

  if (m_interface == "")
    servaddr.sin_addr.s_addr = htonl(INADDR_ANY);
  else
  {
    struct addrinfo hints = {};

    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    hints.ai_protocol = IPPROTO_UDP;
    hints.ai_flags = 0;

    struct addrinfo* results = nullptr;
    int errorCode = getaddrinfo(m_interface.c_str(), nullptr, &hints, &results);

    if (errorCode != 0 || results == nullptr)
    {
      NetDebugOut("NetSocketListener::Bind() failed to lookup address \"{}\": {}\n", m_interface, gai_strerrorA(errorCode));

      NetCloseSocket(m_sockfd);
      m_sockfd = static_cast<SOCKET>(-1);
      m_binding = false;
      return NetFailed;
    }

    sockaddr_in& sin = *(sockaddr_in*)results[0].ai_addr;
    servaddr.sin_addr = sin.sin_addr;
    freeaddrinfo(results);
  }

  // Bind socket to port
  int bindAttempts = 0;
  while ((bind(m_sockfd, (sockaddr*)&servaddr, sizeof(servaddr)) == -1) && m_binding)
  {
    if ((bindAttempts++ == 5) || (!NetIsAddrInUse))
    {
      m_binding = false;
      return NetFailed;
    }
    NetDebugOut("NETLIB: Failed to bind to port %d: %s\n", m_port, strerror(NetGetLastError()));
    NetSleep(bindAttempts * 100);
  }

  // If port was 0, let's see what the system assigned
  if (m_port == 0)
  {
    NetSocketLenType addr_len = sizeof(servaddr);
    if (getsockname(m_sockfd, (sockaddr*)&servaddr, &addr_len) == -1)
    {
      NetDebugOut("NETLIB: Failed to get system assigned port number\n");
      return NetFailed;
    }
    m_port = ntohs(servaddr.sin_port);
  }

  if (m_binding)
  {
    m_binding = false;
    return NetOk;
  }
  return NetFailed;
}

NetIpAddress NetSocketListener::GetListenAddress() const
{
  NetIpAddress addr;

  socklen_t size = sizeof(addr);

  getsockname(m_sockfd, (sockaddr*)&addr, &size);
  return addr;
}

NetRetCode NetSocketListener::EnableBroadcast()
{
  int opt = 1;
  int result = setsockopt(m_sockfd, SOL_SOCKET, SO_BROADCAST, (char*)&opt, sizeof(int));

  if (result == 0)
    return NetOk;

  return NetFailed;
}

void NetSocketListener::AppDebugOutNetSocketError(int _errorCode)
{
  switch (_errorCode)
  {
    case WSAEINTR:
      // Interrupted function call : not really an error, we've just been shut down            
      break;

    case WSAECONNRESET:
      // On a UDP socket, this means that we received an ICMP Port Unreachable message
      break;

    default:
      DebugTrace("NetSocketListener(%s) : Error reading UDP data (errno=%d)\n", m_name.c_str(), _errorCode);
      break;
  }
}

NetRetCode NetSocketListener::StartListening(NetCallBack functionPointer)
{
  // Ensure that we are bound 
  NetRetCode ret = NetOk;
  if ((ret = Bind()) != NetOk)
    return ret;

  NetIpAddress clientaddr;
  memset(&clientaddr, 0, sizeof(clientaddr));

  // Make sure incoming arguments make sense
  if (functionPointer == static_cast<NetCallBack>(nullptr))
    return NetBadArgs;

  // Signal that we should be listening
  m_listening = true;

  auto packet = new NetUdpPacket();

  while (m_listening)
  {
    NetSocketLenType clientAddrLen = sizeof(packet->m_clientAddress);

    packet->m_length = recvfrom(m_sockfd, packet->m_data, MAX_PACKET_SIZE, 0, (struct sockaddr*)&packet->m_clientAddress,
                                &clientAddrLen);

    if (packet->m_length <= 0)
    {
      int errorCode = NetGetLastError();
      AppDebugOutNetSocketError(errorCode);
      // Cycle round and reuse the packet
    }
    else
    {
      // Call function pointer with datagram data (type is NetUdpPacket) -
      // the function pointed to must free NetUdpPacket passed in
      (*functionPointer)(packet);
      packet = new NetUdpPacket();
    }
  }

  delete packet;

  return NetOk;
}

void NetSocketListener::StopListening()
{
  if (!m_listening)
    return;

  m_listening = false;
  m_binding = false;
  if (static_cast<int>(m_sockfd) >= 0)
    shutdown(m_sockfd, 0);
  NetCloseSocket(m_sockfd);
  NetSleep(250);
  m_sockfd = -1;
}
