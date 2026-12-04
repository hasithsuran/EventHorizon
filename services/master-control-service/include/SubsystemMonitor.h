// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

/**
 * @file SubsystemMonitor.h
 * @brief Tracks the link state of the vehicle controllers from their CAN
 *        heartbeats, and the battery and power source status from the power
 *        controller.
 */

#pragma once
#include <MasterControl/Api.h>
#include <QByteArray>
#include <QObject>
#include <array>
#include <chrono>

class QTimer;

namespace EvH::MasterControl {

/**
 * @class SubsystemMonitor
 * @brief Derives each controller's Api::LinkState, the Api::Battery and the
 *        Api::PowerSource status from CAN frames.
 *
 * - Heartbeat (CAN 0x700 + node ID, [health]): the controller is Online,
 *   Warning or Fault according to its health byte.
 * - Battery status (CAN 0x300, [charge %]), from the power controller: the
 *   battery level follows the charge: Critical below
 *   BATTERY_CRITICAL_PERCENT, Low below BATTERY_LOW_PERCENT, Normal otherwise.
 * - Power source status (CAN 0x301, [type, health, output W (uint16 LE)]),
 *   from the power controller: the type (RTG, solar), its state from the
 *   health byte, and its electrical output. The generator or array has no
 *   controller of its own; the power controller measures and reports it.
 *
 * A controller that has sent no heartbeat for Protocol::HEARTBEAT_TIMEOUT
 * goes Offline; a battery or power source status that old goes Unknown.
 * Everything starts Offline / Unknown.
 *
 * Emits changed() when any of the reported values changes.
 */
class SubsystemMonitor : public QObject
{
    Q_OBJECT
public:
    /// Battery charge thresholds, in %.
    static constexpr int BATTERY_LOW_PERCENT      = 30;
    static constexpr int BATTERY_CRITICAL_PERCENT = 10;

    explicit SubsystemMonitor(QObject *parent = nullptr);

    /**
     * @brief Handles a heartbeat, battery status or power source status frame.
     * @return true if the frame was one of them, false if it is for someone else.
     */
    bool handleFrame(quint32 canId, const QByteArray &data);

    [[nodiscard]] Api::LinkState   link(Api::Subsystem subsystem) const;
    [[nodiscard]] Api::Battery     battery() const { return m_battery; }
    [[nodiscard]] Api::PowerSource powerSource() const { return m_powerSource; }

signals:
    void changed();

private:
    using Clock = std::chrono::steady_clock;

    struct Node
    {
        Api::LinkState    state = Api::LinkState::Offline;
        Clock::time_point lastHeard;
    };

    void onHeartbeat(Api::Subsystem subsystem, const QByteArray &data);
    void onBatteryStatus(const QByteArray &data);
    void onPowerSourceStatus(const QByteArray &data);
    void expire();
    void setLink(Api::Subsystem subsystem, Api::LinkState state);
    void setBattery(const Api::Battery &battery);
    void setPowerSource(const Api::PowerSource &source);

    std::array<Node, Api::SUBSYSTEM_COUNT> m_nodes{};
    Api::Battery                           m_battery;
    Clock::time_point                      m_batteryHeard;
    Api::PowerSource                       m_powerSource;
    Clock::time_point                      m_powerSourceHeard;
    QTimer                                *m_expiryTimer;
};

} // namespace EvH::MasterControl
