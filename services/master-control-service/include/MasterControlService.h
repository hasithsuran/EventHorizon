// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

/**
 * @file MasterControlService.h
 * @brief The master control ECU: register map, CAN protocol and IPC interface.
 */

#pragma once

#include <MasterControl/Api.h>
#include <QObject>
#include <QString>

class QTimer;

namespace EvH::Ipc {
class Socket;
}

namespace EvH::MasterControl {

class CanBus;
class RegisterMap;
class SubsystemMonitor;

/**
 * @class MasterControlService
 * @brief Runs the master control ECU headless: owns the register map, serves
 *        the register protocol on CAN, monitors the vehicle controllers and
 *        offers its IPC interface (Api.h) to any client.
 *
 * The RegisterMap holds the switch states. It changes on:
 * - CAN 0x100 [reg, value]: any node on the bus writes a register;
 * - IPC SetPower / SetChannel: a client sets a switch. The new switch state
 *   is also broadcast on CAN 0x200 [reg, value].
 *
 * CAN 0x101 [reg] read requests are answered on 0x102 [reg, value].
 *
 * The SubsystemMonitor follows the controllers' heartbeats (CAN 0x700 + node
 * ID) and the power controller's battery and power source status (CAN 0x300,
 * 0x301).
 *
 * Every change, and every Api::STATE_INTERVAL, the full Api::SystemState is
 * published on Api::stateEndpoint(). If the CAN interface is missing or fails,
 * the service keeps running, reports busOnline = false and retries the
 * interface every few seconds.
 */
class MasterControlService : public QObject
{
    Q_OBJECT

public:
    explicit MasterControlService(const QString &canInterface, QObject *parent = nullptr);
    ~MasterControlService() override;

    /// Binds the IPC endpoints and opens the CAN interface.
    /// @return false if the IPC endpoints cannot be bound (e.g. already running).
    bool start();

private:
    void onRegisterChanged();
    void onFrameReceived(quint32 canId, const QByteArray &data);
    void onCommand(const QByteArray &topic, const QByteArray &payload);
    void onCanError(const QString &message);
    void openCan();
    void setSwitch(quint8 reg, bool on);
    void publishState();

    [[nodiscard]] Api::SystemState state() const;

    QString           m_canInterface;
    CanBus           *m_can;
    RegisterMap      *m_registers;
    SubsystemMonitor *m_monitor;
    Ipc::Socket      *m_statePublisher;
    Ipc::Socket      *m_commandPuller;
    QTimer           *m_stateTimer;
    QTimer           *m_reopenTimer;
    QString           m_lastCanError; ///< Logged once until the error changes or CAN comes back
};

} // namespace EvH::MasterControl
