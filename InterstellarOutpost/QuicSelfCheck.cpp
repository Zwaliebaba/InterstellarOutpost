#include "pch.h"

#include "QuicSelfCheck.h"

#include "MessageFramer.h"
#include "QuicApi.h"
#include "QuicClientTransport.h"
#include "QuicListener.h"
#include "QuicServerApi.h"

#include <chrono>
#include <cstddef>
#include <format>
#include <functional>
#include <memory>
#include <ostream>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace Game
{

namespace
{

using Clock = std::chrono::steady_clock;

// How long one step may take before it counts as failed. On 127.0.0.1 each takes milliseconds; the bound only turns a
// hang into a failure that CI can report.
constexpr std::chrono::seconds STEP_LIMIT{10};

// How long a refused client is given to turn up at the server's game anyway.
constexpr std::chrono::milliseconds REFUSED_WATCH{500};

constexpr int BURST_COUNT = 1000;

// One line per check, and a count of the failures.
class Report
{
public:
  explicit Report(std::ostream& _out) noexcept
    : m_out(_out)
  {
  }

  void Check(std::string_view _name, bool _passed, std::string_view _detail = {})
  {
    m_out << (_passed ? "pass  " : "FAIL  ") << _name;
    if (!_detail.empty())
    {
      m_out << " (" << _detail << ")";
    }
    // Each line is flushed as it is written, so a check that hangs until CI kills the process still shows how far it got.
    m_out << '\n';
    m_out.flush();
    m_failed += _passed ? 0 : 1;
  }

  [[nodiscard]] int Failed() const noexcept
  {
    return m_failed;
  }

private:
  std::ostream& m_out;
  int m_failed = 0;
};

// True once _done returns true, asking every millisecond; false if STEP_LIMIT passes first.
bool WaitFor(const std::function<bool()>& _done)
{
  const Clock::time_point deadline = Clock::now() + STEP_LIMIT;
  while (!_done())
  {
    if (Clock::now() > deadline)
    {
      return false;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  return true;
}

std::string MillisecondsSince(Clock::time_point _start)
{
  const auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - _start);
  return std::format("{:.1f} ms", static_cast<double>(elapsed.count()) / 1000.0);
}

bool ReceiveWithin(Neuron::Transport& _transport, std::vector<std::byte>& _outMessage)
{
  return WaitFor([&_transport, &_outMessage] { return _transport.Receive(_outMessage); });
}

std::vector<std::byte> Text(std::string_view _text)
{
  std::vector<std::byte> bytes;
  for (const char character : _text)
  {
    bytes.push_back(static_cast<std::byte>(character));
  }
  return bytes;
}

// Message _index of a burst. The lengths run from 0 to 299 bytes, with one message of the largest size in the middle,
// and the bytes depend on the index, so a message lost, repeated, reordered or cut short shows.
std::vector<std::byte> BurstMessage(int _index)
{
  const std::size_t length = _index == BURST_COUNT / 2 ? Neuron::MAX_MESSAGE_BYTES : static_cast<std::size_t>(_index * 37 % 300);
  std::vector<std::byte> bytes(length);
  for (std::size_t offset = 0; offset < length; ++offset)
  {
    bytes[offset] = static_cast<std::byte>((static_cast<std::size_t>(_index) + offset) & 0xFFu);
  }
  return bytes;
}

bool BurstArrives(Neuron::Transport& _from, Neuron::Transport& _to)
{
  for (int index = 0; index < BURST_COUNT; ++index)
  {
    if (!_from.Send(BurstMessage(index)))
    {
      return false;
    }
  }
  std::vector<std::byte> received;
  for (int index = 0; index < BURST_COUNT; ++index)
  {
    if (!ReceiveWithin(_to, received) || received != BurstMessage(index))
    {
      return false;
    }
  }
  return true;
}

// A client and the server's end of the same connection.
struct Connection
{
  std::unique_ptr<Neuron::QuicClientTransport> client;
  std::unique_ptr<Neuron::Transport> server;

  [[nodiscard]] bool IsComplete() const noexcept
  {
    return client != nullptr && server != nullptr;
  }
};

Connection Connect(const std::shared_ptr<Neuron::QuicApi>& _clientApi, Neuron::QuicListener& _listener, std::span<const std::byte> _pin,
                   std::string& _outError)
{
  Connection connection;
  connection.client =
    Neuron::QuicClientTransport::Connect(_clientApi, _listener.Port(), std::vector<std::byte>(_pin.begin(), _pin.end()), _outError);
  if (connection.client != nullptr && !WaitFor([&] { return _listener.Accept(connection.server); }))
  {
    _outError = "the listener never handed the connection over";
    connection.client.reset();
  }
  return connection;
}

} // namespace

int RunQuicSelfCheck(std::ostream& _out)
{
  Report report(_out);
  _out << "quic-check: the game's QUIC connection, both ends in this process over 127.0.0.1\n";

  std::string error;
  Clock::time_point start = Clock::now();
  const std::shared_ptr<Neuron::QuicServerApi> serverApi = Neuron::QuicServerApi::Open(error);
  report.Check("the server makes its certificate and opens MsQuic", serverApi != nullptr, serverApi ? MillisecondsSince(start) : error);
  if (serverApi == nullptr)
  {
    return 1;
  }
  const std::unique_ptr<Neuron::QuicListener> listener = Neuron::QuicListener::Start(serverApi, 0, error);
  report.Check("the listener starts on 127.0.0.1", listener != nullptr, listener ? "port " + std::to_string(listener->Port()) : error);
  const std::shared_ptr<Neuron::QuicApi> clientApi = Neuron::QuicApi::Open(error);
  report.Check("the client opens MsQuic", clientApi != nullptr, clientApi ? "" : error);
  if (listener == nullptr || clientApi == nullptr)
  {
    return 1;
  }
  const std::span<const std::byte> certificate = serverApi->CertificateDer();
  const std::vector<std::byte> pin(certificate.begin(), certificate.end());

  {
    start = Clock::now();
    Connection connection = Connect(clientApi, *listener, pin, error);
    report.Check("a client pinned to the server's certificate connects", connection.IsComplete(),
                 connection.IsComplete() ? MillisecondsSince(start) : error);
    if (connection.IsComplete())
    {
      std::vector<std::byte> received;
      report.Check("a message crosses from the client to the server",
                   connection.client->Send(Text("ping")) && ReceiveWithin(*connection.server, received) && received == Text("ping"));
      report.Check("a message crosses from the server to the client",
                   connection.server->Send(Text("pong")) && ReceiveWithin(*connection.client, received) && received == Text("pong"));
      start = Clock::now();
      const bool toServer = BurstArrives(*connection.client, *connection.server);
      report.Check("a burst of 1000 reaches the server complete and in order", toServer, MillisecondsSince(start));
      start = Clock::now();
      const bool toClient = BurstArrives(*connection.server, *connection.client);
      report.Check("a burst of 1000 reaches the client complete and in order", toClient, MillisecondsSince(start));
    }
  }

  {
    std::vector<std::byte> otherPin = pin;
    otherPin.back() ^= std::byte{0x01};
    const auto refused = Neuron::QuicClientTransport::Connect(clientApi, listener->Port(), otherPin, error);
    report.Check("a client pinned to a certificate one bit different is refused", refused == nullptr, error);
    const auto unpinned = Neuron::QuicClientTransport::Connect(clientApi, listener->Port(), {}, error);
    report.Check("a client with an empty pin is refused", unpinned == nullptr, error);

    // Both refused clients reached the listener. Neither may reach the server's game.
    bool reached = false;
    for (const Clock::time_point until = Clock::now() + REFUSED_WATCH; Clock::now() < until;)
    {
      std::unique_ptr<Neuron::Transport> accepted;
      reached = reached || listener->Accept(accepted);
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    report.Check("no refused client is handed to the server's game", !reached);
  }

  {
    Connection connection = Connect(clientApi, *listener, pin, error);
    if (connection.IsComplete())
    {
      const bool sent = connection.client->Send(Text("last"));
      connection.client->Close();
      start = Clock::now();
      const bool closed = WaitFor([&connection] { return !connection.server->IsOpen(); });
      report.Check("closing the client closes the server's end", closed, MillisecondsSince(start));
      std::vector<std::byte> received;
      report.Check("what the client sent before it closed still arrives",
                   sent && connection.server->Receive(received) && received == Text("last"));
    }
    else
    {
      report.Check("closing the client closes the server's end", false, error);
    }
  }

  {
    Connection connection = Connect(clientApi, *listener, pin, error);
    if (connection.IsComplete())
    {
      connection.server->Close();
      start = Clock::now();
      const bool closed = WaitFor([&connection] { return !connection.client->IsOpen(); });
      report.Check("closing the server's end closes the client", closed && !connection.client->Send(Text("late")),
                   MillisecondsSince(start));
    }
    else
    {
      report.Check("closing the server's end closes the client", false, error);
    }
  }

  {
    Connection connection = Connect(clientApi, *listener, pin, error);
    if (connection.IsComplete())
    {
      start = Clock::now();
      connection.client.reset();
      const std::string destroyed = "destroyed in " + MillisecondsSince(start);
      const bool closed = WaitFor([&connection] { return !connection.server->IsOpen(); });
      report.Check("destroying the client closes the server's end", closed,
                   destroyed + ", seen closed " + MillisecondsSince(start) + " after it began");
    }
    else
    {
      report.Check("destroying the client closes the server's end", false, error);
    }
  }

  {
    Connection connection = Connect(clientApi, *listener, pin, error);
    if (connection.IsComplete())
    {
      start = Clock::now();
      connection.server.reset();
      const std::string destroyed = "destroyed in " + MillisecondsSince(start);
      const bool closed = WaitFor([&connection] { return !connection.client->IsOpen(); });
      report.Check("destroying the server's end closes the client", closed,
                   destroyed + ", seen closed " + MillisecondsSince(start) + " after it began");
    }
    else
    {
      report.Check("destroying the server's end closes the client", false, error);
    }
  }

  {
    Connection connection = Connect(clientApi, *listener, pin, error);
    if (connection.IsComplete())
    {
      const bool refused = !connection.client->Send(std::vector<std::byte>(Neuron::MAX_MESSAGE_BYTES + 1));
      const bool closed = !connection.client->IsOpen() && WaitFor([&connection] { return !connection.server->IsOpen(); });
      report.Check("a message over the limit is not sent, and closes the connection at both ends", refused && closed);
    }
    else
    {
      report.Check("a message over the limit is not sent, and closes the connection at both ends", false, error);
    }
  }

  if (report.Failed() != 0)
  {
    _out << "quic-check: " << report.Failed() << " failed\n";
    return 1;
  }
  _out << "quic-check: all passed\n";
  return 0;
}

} // namespace Game
