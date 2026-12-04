// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

#include <EvH/Ipc.h>

#include <EvH/Log.h>
#include <QSocketNotifier>
#include <QTimer>
#include <zmq.hpp>

namespace EvH::Ipc {

namespace {

constexpr int SEND_HIGH_WATER_MARK = 1000; // messages queued per peer before send() fails

/// One context per process, created on first use.
zmq::context_t &context()
{
    static zmq::context_t instance;
    return instance;
}

zmq::socket_type toZmq(Socket::Type type)
{
    switch (type) {
    case Socket::Type::Publisher:
        return zmq::socket_type::pub;
    case Socket::Type::Subscriber:
        return zmq::socket_type::sub;
    case Socket::Type::Pusher:
        return zmq::socket_type::push;
    case Socket::Type::Puller:
        return zmq::socket_type::pull;
    }
    return zmq::socket_type::pub;
}

QByteArray toByteArray(const zmq::message_t &message)
{
    return {static_cast<const char *>(message.data()), static_cast<qsizetype>(message.size())};
}

} // namespace

std::string endpoint(std::string_view service, std::string_view channel)
{
    return fmt::format("ipc://@eventhorizon/{}/{}", service, channel);
}

struct Socket::Private
{
    zmq::socket_t    socket;
    QSocketNotifier *notifier = nullptr;
};

Socket::Socket(Type type, QObject *parent)
    : QObject(parent)
    , m_type(type)
    , d(std::make_unique<Private>(Private{zmq::socket_t(context(), toZmq(type))}))
{
    d->socket.set(zmq::sockopt::linger, 0);

    switch (type) {
    case Type::Publisher:
        d->socket.set(zmq::sockopt::sndhwm, SEND_HIGH_WATER_MARK);
        break;
    case Type::Pusher:
        d->socket.set(zmq::sockopt::sndhwm, SEND_HIGH_WATER_MARK);
        // Queue only for completed connections: no commands pile up while the service is down
        d->socket.set(zmq::sockopt::immediate, true);
        break;
    case Type::Subscriber:
        d->socket.set(zmq::sockopt::subscribe, "");
        [[fallthrough]];
    case Type::Puller: {
        // ZMQ_FD is edge-triggered: it signals that the socket's events may have
        // changed, so readPending() drains until ZeroMQ reports nothing pending.
        const auto fd = d->socket.get(zmq::sockopt::fd);
        d->notifier   = new QSocketNotifier(fd, QSocketNotifier::Read, this);
        QObject::connect(d->notifier, &QSocketNotifier::activated, this, &Socket::readPending);
        // Messages can already be queued before the first edge
        QTimer::singleShot(0, this, &Socket::readPending);
        break;
    }
    }
}

Socket::~Socket() = default;

bool Socket::bind(const std::string &endpoint)
{
    try {
        d->socket.bind(endpoint);
        return true;
    } catch (const zmq::error_t &e) {
        Log::error("IPC: cannot bind {}: {}", endpoint, e.what());
        return false;
    }
}

bool Socket::connect(const std::string &endpoint)
{
    try {
        d->socket.connect(endpoint);
        return true;
    } catch (const zmq::error_t &e) {
        Log::error("IPC: cannot connect to {}: {}", endpoint, e.what());
        return false;
    }
}

bool Socket::send(std::string_view topic, const QByteArray &payload)
{
    if (m_type != Type::Publisher && m_type != Type::Pusher) {
        Log::error("IPC: send() on a socket that only receives");
        return false;
    }
    try {
        const auto sentTopic = d->socket.send(zmq::buffer(topic),
                                              zmq::send_flags::sndmore | zmq::send_flags::dontwait);
        if (!sentTopic) return false; // would block: no peer, or its queue is full
        // The second frame of a multipart message is queued with the first
        d->socket.send(zmq::buffer(payload.constData(), static_cast<std::size_t>(payload.size())),
                       zmq::send_flags::dontwait);
        return true;
    } catch (const zmq::error_t &e) {
        Log::error("IPC: send failed: {}", e.what());
        return false;
    }
}

void Socket::readPending()
{
    try {
        while (d->socket.get(zmq::sockopt::events) & ZMQ_POLLIN) {
            zmq::message_t topic;
            if (!d->socket.recv(topic, zmq::recv_flags::dontwait)) return;

            zmq::message_t payload;
            if (topic.more()) (void)d->socket.recv(payload, zmq::recv_flags::dontwait);
            // Drop any further frames: the protocol has exactly two
            bool extra = payload.more();
            while (extra) {
                zmq::message_t ignored;
                (void)d->socket.recv(ignored, zmq::recv_flags::dontwait);
                extra = ignored.more();
            }

            emit received(toByteArray(topic), toByteArray(payload));
        }
    } catch (const zmq::error_t &e) {
        Log::error("IPC: receive failed: {}", e.what());
    }
}

} // namespace EvH::Ipc
