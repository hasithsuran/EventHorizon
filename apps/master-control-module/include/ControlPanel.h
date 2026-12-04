// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

/**
 * @file ControlPanel.h
 * @brief Controller behind the QML control panel: a client of master-control-service.
 */

#pragma once
#include <MasterControl/Api.h>
#include <QList>
#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

class QTimer;

namespace EvH::Ipc {
class Socket;
}

namespace EvH::MasterControl {

/**
 * @class ControlPanel
 * @brief Shows the state of master-control-service in QML and sends it the
 *        panel's switch commands.
 *
 * The panel holds no state of its own: master-control-service owns the
 * register map and the CAN bus, and publishes its Api::SystemState. Every
 * property below reflects the last state received, and changes only when a
 * new state says so, whatever caused it (a click here, or a register write
 * over CAN). setPower() and setChannel() send commands; the switches move
 * when the service's next state confirms them.
 *
 * The service reports states, not presentation: subsystemStates holds a
 * LinkState per Subsystem, batteryLevel a BatteryLevel, powerSourceType and
 * powerSourceState the primary power source. How they are shown (e.g. LED
 * colours) is decided in QML.
 *
 * If no state arrives for Api::STATE_TIMEOUT, serviceOnline turns false, and
 * the subsystems, battery and power source read as Offline / Unknown (the
 * last state is no longer known to be true). The connection is re-established
 * automatically when the service returns.
 *
 * The object is created by main() and handed to Main.qml as a required
 * property, so it is not creatable from QML.
 */
class ControlPanel : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("ControlPanel is owned by the application and passed to Main.qml")

    Q_PROPERTY(bool powerOn READ powerOn NOTIFY powerOnChanged FINAL)
    Q_PROPERTY(QList<bool> channelStates READ channelStates NOTIFY channelStatesChanged FINAL)
    Q_PROPERTY(int channelCount READ channelCount CONSTANT FINAL)
    Q_PROPERTY(QList<int> subsystemStates READ subsystemStates NOTIFY subsystemStatesChanged FINAL)
    Q_PROPERTY(int batteryLevel READ batteryLevel NOTIFY batteryChanged FINAL)
    Q_PROPERTY(int batteryCharge READ batteryCharge NOTIFY batteryChanged FINAL)
    Q_PROPERTY(int powerSourceType READ powerSourceType NOTIFY powerSourceChanged FINAL)
    Q_PROPERTY(int powerSourceState READ powerSourceState NOTIFY powerSourceChanged FINAL)
    Q_PROPERTY(int powerSourceOutput READ powerSourceOutput NOTIFY powerSourceChanged FINAL)
    Q_PROPERTY(QString canInterface READ canInterface NOTIFY canInterfaceChanged FINAL)
    Q_PROPERTY(bool busOnline READ busOnline NOTIFY busOnlineChanged FINAL)
    Q_PROPERTY(bool serviceOnline READ serviceOnline NOTIFY serviceOnlineChanged FINAL)

public:
    /// Index into subsystemStates. Values match Api::Subsystem.
    enum Subsystem { Rems, Rad, Thermal, Arm, Mobility, Power };
    Q_ENUM(Subsystem)

    /// Link state of a subsystem. Values match Api::LinkState.
    enum LinkState { Offline, Online, Warning, Fault };
    Q_ENUM(LinkState)

    /// Battery charge level. Values match Api::BatteryLevel.
    enum BatteryLevel { Unknown, Normal, Low, Critical };
    Q_ENUM(BatteryLevel)

    /// Primary power source type. Values match Api::PowerSourceType.
    enum PowerSourceType { UnknownSource, Rtg, Solar };
    Q_ENUM(PowerSourceType)

    /// Connects to master-control-service. The service need not be running yet.
    explicit ControlPanel(QObject *parent = nullptr);
    ~ControlPanel() override;

    bool        powerOn() const { return m_state.powerOn; }
    QList<bool> channelStates() const;
    int         channelCount() const { return Api::CHANNEL_COUNT; }
    /// One LinkState per Subsystem; all Offline while the service is offline.
    QList<int> subsystemStates() const;
    /// A BatteryLevel; Unknown while the service is offline.
    int batteryLevel() const;
    /// State of charge in % (0–100), or -1 while the battery level is Unknown.
    int batteryCharge() const;
    /// A PowerSourceType; UnknownSource while the service is offline.
    int powerSourceType() const;
    /// The power source's LinkState; Offline while the service is offline.
    int powerSourceState() const;
    /// Power source output in W, or -1 while unknown.
    int     powerSourceOutput() const;
    QString canInterface() const { return m_state.canInterface; }
    /// The service is reachable and its CAN interface is open.
    bool busOnline() const { return m_serviceOnline && m_state.busOnline; }
    /// A state arrived from master-control-service within Api::STATE_TIMEOUT.
    bool serviceOnline() const { return m_serviceOnline; }

    /// Asks the service to set the power switch.
    Q_INVOKABLE void setPower(bool on);

    /// Asks the service to set channel @p index (0-based).
    Q_INVOKABLE void setChannel(int index, bool on);

signals:
    void powerOnChanged();
    void channelStatesChanged();
    void subsystemStatesChanged();
    void batteryChanged();
    void powerSourceChanged();
    void canInterfaceChanged();
    void busOnlineChanged();
    void serviceOnlineChanged();

private:
    void onMessage(const QByteArray &topic, const QByteArray &payload);
    void applyState(const Api::SystemState &state);
    void setServiceOnline(bool online);
    void sendCommand(std::string_view topic, const QByteArray &payload);

    Ipc::Socket     *m_stateSubscriber;
    Ipc::Socket     *m_commandPusher;
    QTimer          *m_timeout;
    Api::SystemState m_state;
    bool             m_serviceOnline = false;
};

} // namespace EvH::MasterControl
