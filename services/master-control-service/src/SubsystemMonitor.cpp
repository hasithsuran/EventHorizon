// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

#include <SubsystemMonitor.h>

#include <EvH/Log.h>
#include <Protocol.h>
#include <QTimer>

namespace EvH::MasterControl {

using namespace std::chrono_literals;

namespace {

constexpr auto EXPIRY_CHECK_INTERVAL = 250ms; // how often timeouts are checked

static_assert(Protocol::NodeId::LAST - Protocol::NodeId::FIRST + 1 == Api::SUBSYSTEM_COUNT,
              "One heartbeat node ID per Api::Subsystem");

Api::LinkState linkFromHealth(quint8 health)
{
    if (health == Protocol::Health::OK) return Api::LinkState::Online;
    if (health == Protocol::Health::WARNING) return Api::LinkState::Warning;
    return Api::LinkState::Fault;
}

Api::BatteryLevel levelFromCharge(int charge)
{
    if (charge < SubsystemMonitor::BATTERY_CRITICAL_PERCENT) return Api::BatteryLevel::Critical;
    if (charge < SubsystemMonitor::BATTERY_LOW_PERCENT) return Api::BatteryLevel::Low;
    return Api::BatteryLevel::Normal;
}

Api::PowerSourceType sourceTypeFromByte(quint8 type)
{
    switch (type) {
    case Protocol::PowerSourceType::RTG:
        return Api::PowerSourceType::Rtg;
    case Protocol::PowerSourceType::SOLAR:
        return Api::PowerSourceType::Solar;
    default:
        return Api::PowerSourceType::Unknown;
    }
}

} // namespace

SubsystemMonitor::SubsystemMonitor(QObject *parent)
    : QObject(parent)
    , m_expiryTimer(new QTimer(this))
{
    m_expiryTimer->setInterval(EXPIRY_CHECK_INTERVAL);
    connect(m_expiryTimer, &QTimer::timeout, this, &SubsystemMonitor::expire);
    m_expiryTimer->start();
}

Api::LinkState SubsystemMonitor::link(Api::Subsystem subsystem) const
{
    return m_nodes.at(static_cast<std::size_t>(subsystem)).state;
}

bool SubsystemMonitor::handleFrame(quint32 canId, const QByteArray &data)
{
    using namespace Protocol;

    if (canId == CanId::BATTERY_STATUS) {
        onBatteryStatus(data);
        return true;
    }
    if (canId == CanId::POWER_SOURCE_STATUS) {
        onPowerSourceStatus(data);
        return true;
    }
    if (canId >= CanId::HEARTBEAT_BASE + NodeId::FIRST
        && canId <= CanId::HEARTBEAT_BASE + NodeId::LAST) {
        const auto node = static_cast<int>(canId - CanId::HEARTBEAT_BASE);
        onHeartbeat(static_cast<Api::Subsystem>(node - NodeId::FIRST), data);
        return true;
    }
    return false;
}

void SubsystemMonitor::onHeartbeat(Api::Subsystem subsystem, const QByteArray &data)
{
    m_nodes.at(static_cast<std::size_t>(subsystem)).lastHeard = Clock::now();
    // A heartbeat without a payload reads as OK
    setLink(subsystem,
            linkFromHealth(data.isEmpty() ? Protocol::Health::OK : static_cast<quint8>(data[0])));
}

void SubsystemMonitor::onBatteryStatus(const QByteArray &data)
{
    if (data.isEmpty()) {
        Log::debug("Battery status without a charge byte ignored");
        return;
    }
    m_batteryHeard   = Clock::now();
    const int charge = qMin(static_cast<int>(static_cast<quint8>(data[0])), 100);
    setBattery({levelFromCharge(charge), charge});
}

void SubsystemMonitor::onPowerSourceStatus(const QByteArray &data)
{
    if (data.size() < 4) {
        Log::debug("Power source status with {} bytes ignored (expected 4)", data.size());
        return;
    }
    m_powerSourceHeard = Clock::now();
    const int output   = static_cast<quint8>(data[2]) | (static_cast<quint8>(data[3]) << 8);
    setPowerSource({sourceTypeFromByte(static_cast<quint8>(data[0])),
                    linkFromHealth(static_cast<quint8>(data[1])), output});
}

void SubsystemMonitor::expire()
{
    const auto now = Clock::now();
    for (int i = 0; i < Api::SUBSYSTEM_COUNT; ++i) {
        const Node &node = m_nodes.at(i);
        if (node.state != Api::LinkState::Offline
            && now - node.lastHeard >= Protocol::HEARTBEAT_TIMEOUT)
            setLink(static_cast<Api::Subsystem>(i), Api::LinkState::Offline);
    }
    if (m_battery.level != Api::BatteryLevel::Unknown
        && now - m_batteryHeard >= Protocol::HEARTBEAT_TIMEOUT)
        setBattery({});
    if (m_powerSource.state != Api::LinkState::Offline
        && now - m_powerSourceHeard >= Protocol::HEARTBEAT_TIMEOUT)
        setPowerSource({});
}

void SubsystemMonitor::setLink(Api::Subsystem subsystem, Api::LinkState state)
{
    Node &node = m_nodes.at(static_cast<std::size_t>(subsystem));
    if (node.state == state) return;

    const auto name = Api::toString(subsystem);
    const auto from = Api::toString(node.state);
    if (state == Api::LinkState::Online)
        Log::info("Subsystem {}: {} -> {}", name, from, Api::toString(state));
    else
        Log::warn("Subsystem {}: {} -> {}", name, from, Api::toString(state));

    node.state = state;
    emit changed();
}

void SubsystemMonitor::setBattery(const Api::Battery &battery)
{
    if (battery == m_battery) return;

    if (battery.level != m_battery.level) {
        const auto from = Api::toString(m_battery.level);
        const auto to   = Api::toString(battery.level);
        if (battery.level == Api::BatteryLevel::Normal)
            Log::info("Battery: {} -> {} ({} %)", from, to, *battery.charge);
        else if (battery.charge)
            Log::warn("Battery: {} -> {} ({} %)", from, to, *battery.charge);
        else
            Log::warn("Battery: {} -> {}", from, to);
    }

    m_battery = battery;
    emit changed();
}

void SubsystemMonitor::setPowerSource(const Api::PowerSource &source)
{
    if (source == m_powerSource) return;

    if (source.type != m_powerSource.type || source.state != m_powerSource.state) {
        const auto type = Api::toString(source.type);
        const auto from = Api::toString(m_powerSource.state);
        const auto to   = Api::toString(source.state);
        if (source.state == Api::LinkState::Online)
            Log::info("Power source {}: {} -> {} ({} W)", type, from, to, *source.output);
        else if (source.output)
            Log::warn("Power source {}: {} -> {} ({} W)", type, from, to, *source.output);
        else
            Log::warn("Power source: {} -> {}", from, to);
    }

    m_powerSource = source;
    emit changed();
}

} // namespace EvH::MasterControl
