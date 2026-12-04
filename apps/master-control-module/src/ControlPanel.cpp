// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

#include <ControlPanel.h>
#include <EvH/Ipc.h>
#include <EvH/Log.h>
#include <QTimer>
#include <string_view>
#include <utility>

namespace EvH::MasterControl {

static_assert(ControlPanel::Power == static_cast<int>(Api::Subsystem::Power)
                  && ControlPanel::Power + 1 == Api::SUBSYSTEM_COUNT,
              "ControlPanel::Subsystem must match Api::Subsystem");
static_assert(ControlPanel::Fault == static_cast<int>(Api::LinkState::Fault),
              "ControlPanel::LinkState must match Api::LinkState");
static_assert(ControlPanel::Critical == static_cast<int>(Api::BatteryLevel::Critical),
              "ControlPanel::BatteryLevel must match Api::BatteryLevel");
static_assert(ControlPanel::Solar == static_cast<int>(Api::PowerSourceType::Solar),
              "ControlPanel::PowerSourceType must match Api::PowerSourceType");

ControlPanel::ControlPanel(QObject *parent)
    : QObject(parent)
    , m_stateSubscriber(new Ipc::Socket(Ipc::Socket::Type::Subscriber, this))
    , m_commandPusher(new Ipc::Socket(Ipc::Socket::Type::Pusher, this))
    , m_timeout(new QTimer(this))
{
    m_timeout->setSingleShot(true);
    m_timeout->setInterval(Api::STATE_TIMEOUT);
    connect(m_timeout, &QTimer::timeout, this, [this] {
        Log::warn("No state from {} for {} ms; showing it offline", Api::SERVICE_NAME,
                  Api::STATE_TIMEOUT.count());
        setServiceOnline(false);
    });

    connect(m_stateSubscriber, &Ipc::Socket::received, this, &ControlPanel::onMessage);
    // ZeroMQ connects (and reconnects) in the background: the service may start later
    m_stateSubscriber->connect(Api::stateEndpoint());
    m_commandPusher->connect(Api::commandEndpoint());
    Log::info("Waiting for {} on {}", Api::SERVICE_NAME, Api::stateEndpoint());
}

ControlPanel::~ControlPanel() = default;

QList<bool> ControlPanel::channelStates() const
{
    return QList<bool>(m_state.channels.begin(), m_state.channels.end());
}

QList<int> ControlPanel::subsystemStates() const
{
    QList<int> states;
    states.reserve(Api::SUBSYSTEM_COUNT);
    for (Api::LinkState state : m_state.subsystems)
        states.append(m_serviceOnline ? static_cast<int>(state) : Offline);
    return states;
}

int ControlPanel::batteryLevel() const
{
    return m_serviceOnline ? static_cast<int>(m_state.battery.level) : Unknown;
}

int ControlPanel::batteryCharge() const
{
    return m_serviceOnline ? m_state.battery.charge.value_or(-1) : -1;
}

int ControlPanel::powerSourceType() const
{
    return m_serviceOnline ? static_cast<int>(m_state.powerSource.type) : UnknownSource;
}

int ControlPanel::powerSourceState() const
{
    return m_serviceOnline ? static_cast<int>(m_state.powerSource.state) : Offline;
}

int ControlPanel::powerSourceOutput() const
{
    return m_serviceOnline ? m_state.powerSource.output.value_or(-1) : -1;
}

void ControlPanel::setPower(bool on)
{
    sendCommand(Api::Topic::SET_POWER, Api::encode(Api::SetPower{on}));
}

void ControlPanel::setChannel(int index, bool on)
{
    if (index < 0 || index >= Api::CHANNEL_COUNT) {
        Log::warn("setChannel: index {} out of range [0, {})", index, Api::CHANNEL_COUNT);
        return;
    }
    sendCommand(Api::Topic::SET_CHANNEL, Api::encode(Api::SetChannel{index, on}));
}

void ControlPanel::sendCommand(std::string_view topic, const QByteArray &payload)
{
    if (!m_commandPusher->send(topic, payload))
        Log::warn("{} is not reachable; '{}' command dropped", Api::SERVICE_NAME, topic);
}

void ControlPanel::onMessage(const QByteArray &topic, const QByteArray &payload)
{
    if (std::string_view(topic.constData(), static_cast<std::size_t>(topic.size()))
        != Api::Topic::STATE)
        return;

    const auto state = Api::decodeState(payload);
    if (!state) {
        Log::warn("Malformed state from {} ignored: {}", Api::SERVICE_NAME, payload);
        return;
    }
    m_timeout->start();
    applyState(*state);
    setServiceOnline(true);
}

void ControlPanel::applyState(const Api::SystemState &state)
{
    const Api::SystemState previous = std::exchange(m_state, state);
    if (state == previous) return;
    Log::debug("State changed: {}", Api::encode(state));

    if (state.powerOn != previous.powerOn) emit powerOnChanged();
    if (state.channels != previous.channels) emit channelStatesChanged();
    if (state.subsystems != previous.subsystems) emit subsystemStatesChanged();
    if (state.battery != previous.battery) emit batteryChanged();
    if (state.powerSource != previous.powerSource) emit powerSourceChanged();
    if (state.canInterface != previous.canInterface) emit canInterfaceChanged();
    if (state.busOnline != previous.busOnline) emit busOnlineChanged();
}

void ControlPanel::setServiceOnline(bool online)
{
    if (online == m_serviceOnline) return;
    m_serviceOnline = online;
    if (online) Log::info("{} is online", Api::SERVICE_NAME);
    emit serviceOnlineChanged();
    // These also depend on the service being online
    emit busOnlineChanged();
    emit subsystemStatesChanged();
    emit batteryChanged();
    emit powerSourceChanged();
}

} // namespace EvH::MasterControl
