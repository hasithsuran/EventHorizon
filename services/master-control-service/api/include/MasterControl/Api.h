// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

/**
 * @file Api.h
 * @brief The IPC interface of master-control-service: endpoints, message
 *        topics and their JSON payloads.
 *
 * Shared by the service and its clients, so both sides encode and decode
 * messages the same way. The interface describes the master control unit
 * only (switches, monitored subsystems, battery, power source); how a client
 * presents it is up to the client.
 *
 * Messages, as (channel, pattern): topic → JSON payload:
 * - `state` (service PUB → client SUB): `state` → SystemState, e.g.
 *   `{"powerOn": true, "channels": [true, false, false, false],
 *   "subsystems": {"rems": "online", "rad": "offline", "thermal": "warning",
 *   "arm": "online", "mobility": "fault", "power": "online"},
 *   "battery": {"level": "low", "charge": 22},
 *   "powerSource": {"type": "rtg", "state": "online", "output": 98},
 *   "busOnline": true, "canInterface": "vcan0"}`
 * - `command` (client PUSH → service PULL): `setPower` → `{"on": true}`
 * - `command` (client PUSH → service PULL): `setChannel` → `{"index": 0, "on": true}`
 *
 * The service publishes the state on every change and at least every
 * STATE_INTERVAL, so a client that connects late gets it within that time,
 * and a client that hears nothing for STATE_TIMEOUT treats the service as
 * offline.
 */

#pragma once

#include <QByteArray>
#include <QString>
#include <array>
#include <chrono>
#include <optional>
#include <string>
#include <string_view>

namespace EvH::MasterControl::Api {

/// Service name: the log tag, the executable and the first part of its endpoints.
constexpr std::string_view SERVICE_NAME = "master-control-service";

constexpr int CHANNEL_COUNT = 4; ///< Channel switches CH1..CH4

/// The service publishes the state at least this often.
constexpr auto STATE_INTERVAL = std::chrono::milliseconds(1000);
/// A client treats the service as offline when no state arrived for this long.
constexpr auto STATE_TIMEOUT = std::chrono::milliseconds(3000);

/// Message topics (the first frame of every message).
namespace Topic {
constexpr std::string_view STATE       = "state";
constexpr std::string_view SET_POWER   = "setPower";
constexpr std::string_view SET_CHANNEL = "setChannel";
} // namespace Topic

/// Endpoint the service publishes SystemState on.
[[nodiscard]] std::string stateEndpoint();
/// Endpoint the service receives commands on.
[[nodiscard]] std::string commandEndpoint();

/// Vehicle controllers the master control unit monitors on the CAN bus.
/// JSON keys in SystemState::subsystems: the names in parentheses.
enum class Subsystem {
    Rems,     ///< REMS weather station ("rems")
    Rad,      ///< RAD radiation detector ("rad")
    Thermal,  ///< Thermal controller ("thermal")
    Arm,      ///< Robotic arm controller ("arm")
    Mobility, ///< Rocker-bogie motor controller ("mobility")
    Power,    ///< Power controller: battery and power source ("power")
};
constexpr int SUBSYSTEM_COUNT = 6;

/// Link state of a monitored controller, from its CAN heartbeat. Also used
/// for the power source, from the power controller's power source status.
enum class LinkState {
    Offline, ///< No heartbeat yet, or none for the heartbeat timeout ("offline")
    Online,  ///< Heartbeat received, controller reports OK ("online")
    Warning, ///< Heartbeat received, controller reports a warning ("warning")
    Fault,   ///< Heartbeat received, controller reports a fault ("fault")
};

/// Battery charge level, from the power controller's battery status.
enum class BatteryLevel {
    Unknown,  ///< No battery status yet, or none for the heartbeat timeout ("unknown")
    Normal,   ///< Charge at or above the low threshold ("normal")
    Low,      ///< Charge below the low threshold ("low")
    Critical, ///< Charge below the critical threshold ("critical")
};

/// Battery status as last reported by the power controller.
struct Battery
{
    BatteryLevel       level = BatteryLevel::Unknown;
    std::optional<int> charge; ///< State of charge in % (0–100); empty while Unknown

    bool operator==(const Battery &) const = default;
};

/// Kind of primary power source, as reported by the power controller.
enum class PowerSourceType {
    Unknown, ///< No power source status yet, or none for the heartbeat timeout ("unknown")
    Rtg,     ///< Radioisotope thermoelectric generator, e.g. an MMRTG ("rtg")
    Solar,   ///< Solar array ("solar")
};

/// Primary power source status as last reported by the power controller.
struct PowerSource
{
    PowerSourceType    type  = PowerSourceType::Unknown;
    LinkState          state = LinkState::Offline; ///< Offline while Unknown
    std::optional<int> output;                     ///< Electrical output in W; empty while Unknown

    bool operator==(const PowerSource &) const = default;
};

/// The state of the master control unit: switches, monitored subsystems,
/// battery, power source and CAN bus status.
struct SystemState
{
    bool                                   powerOn = false;
    std::array<bool, CHANNEL_COUNT>        channels{};
    std::array<LinkState, SUBSYSTEM_COUNT> subsystems{}; ///< Indexed by Subsystem
    Battery                                battery;
    PowerSource                            powerSource;
    bool                                   busOnline = false; ///< CAN interface open
    QString                                canInterface;      ///< e.g. "vcan0"

    [[nodiscard]] LinkState subsystem(Subsystem s) const
    {
        return subsystems.at(static_cast<std::size_t>(s));
    }

    bool operator==(const SystemState &) const = default;
};

/// Turns the power switch on or off.
struct SetPower
{
    bool on = false;
};

/// Turns channel switch @c index (0-based) on or off.
struct SetChannel
{
    int  index = 0;
    bool on    = false;
};

/// @name Names
/// The names used in the JSON payloads (and in logs), e.g. "rems", "online", "low".
/// @{
[[nodiscard]] std::string_view toString(Subsystem subsystem);
[[nodiscard]] std::string_view toString(LinkState state);
[[nodiscard]] std::string_view toString(BatteryLevel level);
[[nodiscard]] std::string_view toString(PowerSourceType type);
/// @}

/// @name JSON encoding
/// encode() produces a compact JSON object; decode*() return std::nullopt for
/// payloads that are not valid JSON, miss a field or hold an unknown name.
/// @{
[[nodiscard]] QByteArray encode(const SystemState &state);
[[nodiscard]] QByteArray encode(const SetPower &command);
[[nodiscard]] QByteArray encode(const SetChannel &command);

[[nodiscard]] std::optional<SystemState> decodeState(const QByteArray &payload);
[[nodiscard]] std::optional<SetPower>    decodeSetPower(const QByteArray &payload);
[[nodiscard]] std::optional<SetChannel>  decodeSetChannel(const QByteArray &payload);
/// @}

} // namespace EvH::MasterControl::Api
