// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

#include <MasterControlService.h>

#include <CanBus.h>
#include <EvH/Ipc.h>
#include <EvH/Log.h>
#include <Protocol.h>
#include <QTimer>
#include <RegisterMap.h>
#include <SubsystemMonitor.h>
#include <chrono>
#include <string_view>

namespace EvH::MasterControl {

using namespace Protocol;
using namespace std::chrono_literals;

namespace {

constexpr auto CAN_REOPEN_INTERVAL = 5s; // retry a missing or failed CAN interface this often

static_assert(Api::CHANNEL_COUNT == Register::CHANNEL_COUNT,
              "IPC and register map disagree on channels");

/// Two-byte [register, value] payload used by the broadcast and read-response frames.
QByteArray registerPayload(quint8 reg, quint8 value)
{
    QByteArray payload(2, Qt::Uninitialized);
    payload[0] = static_cast<char>(reg);
    payload[1] = static_cast<char>(value);
    return payload;
}

bool isTopic(const QByteArray &topic, std::string_view name)
{
    return std::string_view(topic.constData(), static_cast<std::size_t>(topic.size())) == name;
}

} // namespace

MasterControlService::MasterControlService(const QString &canInterface, QObject *parent)
    : QObject(parent)
    , m_canInterface(canInterface)
    , m_can(new CanBus(this))
    , m_registers(new RegisterMap(this))
    , m_monitor(new SubsystemMonitor(this))
    , m_statePublisher(new Ipc::Socket(Ipc::Socket::Type::Publisher, this))
    , m_commandPuller(new Ipc::Socket(Ipc::Socket::Type::Puller, this))
    , m_stateTimer(new QTimer(this))
    , m_reopenTimer(new QTimer(this))
{
    connect(m_registers, &RegisterMap::registerChanged, this,
            &MasterControlService::onRegisterChanged);
    connect(m_monitor, &SubsystemMonitor::changed, this, &MasterControlService::publishState);
    connect(m_can, &CanBus::frameReceived, this, &MasterControlService::onFrameReceived);
    connect(m_can, &CanBus::errorOccurred, this, &MasterControlService::onCanError);
    connect(m_can, &CanBus::openChanged, this, [this](bool open) {
        // Retry while closed; the state carries busOnline to the clients
        if (open)
            m_reopenTimer->stop();
        else
            m_reopenTimer->start();
        publishState();
    });
    connect(m_commandPuller, &Ipc::Socket::received, this, &MasterControlService::onCommand);

    m_stateTimer->setInterval(Api::STATE_INTERVAL);
    connect(m_stateTimer, &QTimer::timeout, this, &MasterControlService::publishState);

    m_reopenTimer->setInterval(CAN_REOPEN_INTERVAL);
    connect(m_reopenTimer, &QTimer::timeout, this, &MasterControlService::openCan);
}

MasterControlService::~MasterControlService() = default;

bool MasterControlService::start()
{
    if (!m_statePublisher->bind(Api::stateEndpoint())
        || !m_commandPuller->bind(Api::commandEndpoint())) {
        Log::critical("Cannot bind the IPC endpoints; is another {} running?", Api::SERVICE_NAME);
        return false;
    }
    Log::info("Publishing state on {}", Api::stateEndpoint());
    Log::info("Receiving commands on {}", Api::commandEndpoint());

    openCan();
    if (!m_can->isOpen()) m_reopenTimer->start();
    m_stateTimer->start();
    publishState();
    return true;
}

void MasterControlService::openCan()
{
    if (m_can->open(m_canInterface)) m_lastCanError.clear();
}

void MasterControlService::onCanError(const QString &message)
{
    // The reopen timer retries every few seconds: log each distinct error once
    if (message == m_lastCanError) {
        Log::debug("{}", message);
        return;
    }
    m_lastCanError = message;
    Log::error("{}; retrying every {} s", message,
               std::chrono::duration_cast<std::chrono::seconds>(CAN_REOPEN_INTERVAL).count());
}

Api::SystemState MasterControlService::state() const
{
    Api::SystemState state;
    state.powerOn = m_registers->read(Register::POWER).value_or(0) != 0;
    for (int i = 0; i < Register::CHANNEL_COUNT; ++i)
        state.channels.at(i) = m_registers->read(Register::CHANNEL_BASE + i).value_or(0) != 0;
    for (int i = 0; i < Api::SUBSYSTEM_COUNT; ++i)
        state.subsystems.at(i) = m_monitor->link(static_cast<Api::Subsystem>(i));
    state.battery      = m_monitor->battery();
    state.powerSource  = m_monitor->powerSource();
    state.busOnline    = m_can->isOpen();
    state.canInterface = m_canInterface;
    return state;
}

void MasterControlService::publishState()
{
    // Restart the interval: the periodic publish only fills quiet periods
    m_stateTimer->start();
    m_statePublisher->send(Api::Topic::STATE, Api::encode(state()));
}

void MasterControlService::onRegisterChanged()
{
    publishState();
}

void MasterControlService::setSwitch(quint8 reg, bool on)
{
    const quint8 value = on ? 1 : 0;
    m_registers->write(reg, value);
    m_can->sendFrame(CanId::SWITCH_BROADCAST, registerPayload(reg, value));
}

void MasterControlService::onCommand(const QByteArray &topic, const QByteArray &payload)
{
    if (isTopic(topic, Api::Topic::SET_POWER)) {
        if (const auto command = Api::decodeSetPower(payload)) {
            Log::debug("IPC: setPower {}", command->on);
            setSwitch(Register::POWER, command->on);
            return;
        }
    } else if (isTopic(topic, Api::Topic::SET_CHANNEL)) {
        if (const auto command = Api::decodeSetChannel(payload)) {
            if (command->index < 0 || command->index >= Register::CHANNEL_COUNT) {
                Log::warn("IPC: setChannel index {} out of range [0, {})", command->index,
                          Register::CHANNEL_COUNT);
                return;
            }
            Log::debug("IPC: setChannel {} {}", command->index, command->on);
            setSwitch(static_cast<quint8>(Register::CHANNEL_BASE + command->index), command->on);
            return;
        }
    } else {
        Log::warn("IPC: unknown command '{}' ignored", topic);
        return;
    }
    Log::warn("IPC: malformed '{}' command ignored: {}", topic, payload);
}

void MasterControlService::onFrameReceived(quint32 canId, const QByteArray &data)
{
    if (m_monitor->handleFrame(canId, data)) return;

    if (canId == CanId::WRITE_REGISTER && data.size() >= 2) {
        m_registers->write(static_cast<quint8>(data[0]), static_cast<quint8>(data[1]));
    } else if (canId == CanId::READ_REQUEST && data.size() >= 1) {
        const quint8 reg    = static_cast<quint8>(data[0]);
        const auto   result = m_registers->read(reg);
        if (!result.has_value()) {
            Log::debug("Read request for unknown register 0x{:02X} ignored", reg);
            return;
        }
        m_can->sendFrame(CanId::READ_RESPONSE, registerPayload(reg, *result));
    }
}

} // namespace EvH::MasterControl
