# ADR-006 — The server runs in the client's process, behind a transport

**Status:** accepted, 2026-12-12. The command and snapshot records below are **amended by ADR-007**, which adds the laser.

## Context

The game is an MMO, but there is one executable for now. The owner chose to run the server inside it today, talking to the client through an in-memory transport that MsQuic replaces later, over two alternatives: only splitting the code, or also moving flight to a fixed tick (it already was one). The goal is that the code on both sides of the connection is the code that will run when they are on different machines.

## Decision

- **The server is authoritative.** `Game::FlightServer` (`GameLogic`) owns every ship. Each tick it reads the commands that have arrived, steps every ship with its latest command, and sends each pilot a snapshot of their ship. The client sends commands and draws snapshots; it does not simulate.
- **A `Transport` carries whole messages, reliably and in order.** `Neuron::Transport` (`NeuronCore`) has `Send`, `Receive`, `Close` and `IsOpen`. `Neuron::LoopbackTransport` is an in-memory pair whose shared queues are locked, so either end can be moved to another thread later. An MsQuic stream will be the second implementation; nothing on either side knows which it has.
- **The server polls; it is not called back.** `Neuron::ConnectionTable` (`NeuronServer`) holds every connection and hands over everything that arrived once a tick, so a message is only ever handled between ticks, on the simulation's thread. Connection ids are never reused.
- **The protocol** (`GameCommon/FlightProtocol.h`): one byte saying which message follows, then the record. Integers are little-endian; floats are their IEEE 754 bits, so a value crosses unchanged. A `ShipCommand` is a direction or none: 2 bytes. A `ShipSnapshot` is the tick, position, velocity, facing and the thrusting flag: 23 bytes. Both sizes follow from the encoding.
- **A command carries no number the server must trust.** It is one of nine values, so a client cannot hand the simulation a NaN or a speed. A malformed message closes the connection that sent it, nothing it sends afterwards counts, and its ship leaves the field.
- **One tick, in order:** the client sends the command, the server ticks, the client takes the snapshots that came back and the scene interpolates between the last two positions, as it did before the split. In one process that adds no latency.
- **`Neuron::TickClock` (`NeuronCore`) is the one seam where wall time becomes ticks** (R16), capped at 0.25 s a frame, as the loop in `Main.cpp` was before.
- **Ships do not collide with each other.** Each flies the field of stations alone, as in the MVP.

## What this forecloses

- **Game state in the client.** A rule the client applies to the ship would disagree with the server's the first time the two are apart; the client draws what it is told.
- **Callbacks from the network into the game.** Messages wait for the next tick.

## Left open

- **Client-side prediction and interpolation delay.** With the server in the process a snapshot arrives in the same tick. Across a network it arrives a round trip later, and the ship will feel that until the client predicts its own ship and reconciles.
- **Other ships.** A snapshot holds only the pilot's own ship. Showing other pilots needs a snapshot of everything nearby, which is where interest management starts.
- **Unreliable data.** Snapshots are sent on a reliable channel. MsQuic offers datagrams, which suit state that the next snapshot replaces anyway.
- **A handshake.** There is no protocol version, login or session yet; the first byte of a message has room for them.
- **Determinism.** The server is the only simulation, so floats need not agree across machines. If prediction arrives, client and server step the same code with the same inputs, and the R16 questions about a deterministic core come back.
