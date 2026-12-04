# ipc

<a href="../../html/index.html">&larr; Back to EventHorizon overview</a>

## Overview

`EvH::Ipc` (`libs/ipc`) is how EventHorizon processes exchange messages
inside the dev container. It wraps [ZeroMQ](https://zeromq.org) (libzmq 4.3,
cppzmq 4.9) in one Qt class, `EvH::Ipc::Socket`, so that messages arrive as Qt
signals in the normal event loop, with no extra threads.

Why ZeroMQ and how it is used: see
<a href="../../html/md_docs_adr_0012_master_control_service_and_zeromq_ipc.html">ADR 0012</a>.

## Endpoints

`EvH::Ipc::endpoint("master-control-service", "state")` returns
`ipc://@eventhorizon/master-control-service/state`.

The `@` makes it a Linux **abstract** Unix socket:

- no file on disk, so there is nothing to create, clean up, or leave stale
  after a crash;
- it lives in the process's network namespace, so every process in the dev
  container can reach it, and nothing outside the container can.

A service binds its endpoints; clients connect. ZeroMQ connects and reconnects
in the background, so a client can start before the service, and keeps
working when the service restarts.

## Messages

Every message has two frames:

1. **topic**: the message type, e.g. `state` or `setPower`;
2. **payload**: the content, UTF-8 JSON by convention.

Each service defines its topics and payloads in its own API library (e.g.
`master-control-api`, `MasterControl/Api.h`), shared with its clients.

## Socket Types

| `Socket::Type` | ZeroMQ | Use | Behaviour |
|---|---|---|---|
| `Publisher` | PUB | Service broadcasts (state, events) | Sends to every connected subscriber; drops messages nobody subscribed to |
| `Subscriber` | SUB | Clients receive broadcasts | Receives every topic; emits `received(topic, payload)` |
| `Pusher` | PUSH | Clients send commands | Queues only for a connected puller (`ZMQ_IMMEDIATE`), so `send()` returns false while the service is down instead of delivering stale commands later |
| `Puller` | PULL | Service receives commands | Fair-queues messages from all pushers; emits `received(topic, payload)` |

`send()` never blocks. All sockets use linger 0, so closing never waits for a
peer.

## Event Loop Integration

Each receiving socket has a `QSocketNotifier` on ZeroMQ's notification file
descriptor (`ZMQ_FD`). That descriptor is edge-triggered: it says "the
socket's state may have changed", not "a message is waiting". So on every
notification, and once when the socket is created, `readPending()` reads
`ZMQ_EVENTS` and receives until no message is pending. Messages are emitted
on the thread that owns the socket.

## Known Limitations

- One ZeroMQ context per process, created on first use.
- Sockets must be used from the thread that created them (as with any
  ZeroMQ socket).
- No request/reply helper yet: commands are fire-and-forget, and their effect
  comes back through the service's published state.
- Payloads are JSON, encoded and decoded by hand in each service's API
  library (e.g. `master-control-api`), with no schema. Every message needs a
  struct plus hand-written `encode`/`decode`, and the Python rover API would
  have to re-implement them. Planned improvement: Protocol Buffers payloads
  (one `.proto` per service API, C++ and Python generated from it), keeping
  the topic frame as a string. Best done before more service APIs are added;
  it needs `libprotobuf-dev` and `protobuf-compiler` in the dev container and
  a new ADR replacing the JSON part of ADR 0012.
