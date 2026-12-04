// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

/**
 * @file Protocol.h
 * @brief CAN identifiers, register addresses and node IDs of the master control ECU.
 *
 * Single definition of the wire protocol documented in the project README.
 */

#pragma once
#include <QtGlobal> // quint8/quint32; <QtTypes> exists only from Qt 6.5
#include <chrono>

namespace EvH::MasterControl::Protocol {

/// CAN identifiers.
namespace CanId {
inline constexpr quint32 WRITE_REGISTER   = 0x100; ///< any node → ECU: [reg, value]
inline constexpr quint32 READ_REQUEST     = 0x101; ///< any node → ECU: [reg]
inline constexpr quint32 READ_RESPONSE    = 0x102; ///< ECU → all nodes: [reg, value]
inline constexpr quint32 SWITCH_BROADCAST = 0x200; ///< ECU → all nodes: [reg, value]
inline constexpr quint32 BATTERY_STATUS   = 0x300; ///< power controller → all: [charge %]
/// power controller → all: [source type, health, output W (uint16, little-endian)]
inline constexpr quint32 POWER_SOURCE_STATUS = 0x301;
inline constexpr quint32 HEARTBEAT_BASE = 0x700; ///< node → all: ID 0x700 + node ID, [health]
} // namespace CanId

/// Register addresses.
namespace Register {
inline constexpr quint8 POWER         = 0x10; ///< Power switch state
inline constexpr quint8 CHANNEL_BASE  = 0x11; ///< Channel CH1..CH4 state: 0x11–0x14
inline constexpr int    CHANNEL_COUNT = 4;
} // namespace Register

/// Node IDs of the controllers that send heartbeats (CAN ID HEARTBEAT_BASE + node ID).
/// Node ID - 1 is the controller's Api::Subsystem value.
namespace NodeId {
inline constexpr quint8 REMS     = 0x01; ///< REMS weather station
inline constexpr quint8 RAD      = 0x02; ///< RAD radiation detector
inline constexpr quint8 THERMAL  = 0x03; ///< Thermal controller
inline constexpr quint8 ARM      = 0x04; ///< Robotic arm controller
inline constexpr quint8 MOBILITY = 0x05; ///< Rocker-bogie motor controller
inline constexpr quint8 POWER
    = 0x06; ///< Power controller (also sends BATTERY_STATUS, POWER_SOURCE_STATUS)
inline constexpr quint8 FIRST = REMS;
inline constexpr quint8 LAST  = POWER;
} // namespace NodeId

/// Health byte of a heartbeat or power source status. Values above FAULT
/// also read as a fault; a heartbeat without a payload reads as OK.
namespace Health {
inline constexpr quint8 OK      = 0;
inline constexpr quint8 WARNING = 1;
inline constexpr quint8 FAULT   = 2;
} // namespace Health

/// Source type byte of a power source status.
namespace PowerSourceType {
inline constexpr quint8 RTG   = 1; ///< Radioisotope thermoelectric generator (MMRTG)
inline constexpr quint8 SOLAR = 2; ///< Solar array
} // namespace PowerSourceType

/// Every node sends a heartbeat every second; a node that has sent none for
/// this long is offline. The battery and power source status time out the
/// same way.
inline constexpr std::chrono::milliseconds HEARTBEAT_TIMEOUT{3000};

} // namespace EvH::MasterControl::Protocol
