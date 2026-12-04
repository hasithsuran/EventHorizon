// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

/**
 * @file Ipc.h
 * @brief Messaging between EventHorizon processes: ZeroMQ sockets driven by
 *        the Qt event loop, on endpoints that exist only inside the container.
 *
 * Every message is two frames: a topic (the message type, e.g. "state") and a
 * payload (UTF-8 JSON by convention). A service binds its sockets, clients
 * connect to them:
 * @code
 * // Service
 * EvH::Ipc::Socket state(EvH::Ipc::Socket::Type::Publisher);
 * state.bind(EvH::Ipc::endpoint("master-control-service", "state"));
 * state.send("state", json);
 *
 * // Client
 * EvH::Ipc::Socket state(EvH::Ipc::Socket::Type::Subscriber);
 * QObject::connect(&state, &EvH::Ipc::Socket::received, onMessage);
 * state.connect(EvH::Ipc::endpoint("master-control-service", "state"));
 * @endcode
 */

#pragma once

#include <QByteArray>
#include <QObject>
#include <memory>
#include <string>
#include <string_view>

namespace EvH::Ipc {

/**
 * @brief Endpoint of one channel of a service.
 *
 * Returns `ipc://@eventhorizon/<service>/<channel>`: a Linux abstract Unix
 * socket. It has no file on disk (nothing to create or clean up) and exists
 * only in the network namespace of the process, so processes in the same
 * container reach it and the host does not.
 */
[[nodiscard]] std::string endpoint(std::string_view service, std::string_view channel);

/**
 * @class Socket
 * @brief One ZeroMQ socket, receiving from the Qt event loop.
 *
 * Supported patterns:
 * - Publisher / Subscriber: one-to-many broadcast (e.g. state). A subscriber
 *   receives every topic. Messages sent while nobody is subscribed are dropped.
 * - Pusher / Puller: many-to-one (e.g. commands to a service). A pusher only
 *   queues messages for a connected puller, so commands are not delivered
 *   late after a service restart.
 *
 * Sending never blocks; send() returns false when the message cannot be
 * queued. Received messages are emitted as received() from the thread that
 * owns the socket. Pending messages are discarded when the socket is
 * destroyed (linger 0), so shutdown never waits for a peer.
 */
class Socket : public QObject
{
    Q_OBJECT

public:
    enum class Type { Publisher, Subscriber, Pusher, Puller };

    explicit Socket(Type type, QObject *parent = nullptr);
    ~Socket() override;

    Socket(const Socket &)            = delete;
    Socket &operator=(const Socket &) = delete;

    [[nodiscard]] Type type() const { return m_type; }

    /// Listens on @p endpoint (services). @return false, logged, on failure.
    bool bind(const std::string &endpoint);

    /// Connects to @p endpoint (clients). The peer need not exist yet: ZeroMQ
    /// connects, and reconnects, in the background. @return false on a bad endpoint.
    bool connect(const std::string &endpoint);

    /// Sends one message without blocking. Only for Publisher and Pusher.
    /// @return true if the message was queued.
    bool send(std::string_view topic, const QByteArray &payload);

signals:
    /// A message arrived (Subscriber and Puller only).
    void received(const QByteArray &topic, const QByteArray &payload);

private:
    void readPending();

    struct Private;
    Type                     m_type;
    std::unique_ptr<Private> d;
};

} // namespace EvH::Ipc
