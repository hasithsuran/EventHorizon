// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

#include <MasterControl/Api.h>

#include <EvH/Ipc.h>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QLatin1String>

namespace EvH::MasterControl::Api {

namespace {

constexpr std::string_view STATE_CHANNEL   = "state";
constexpr std::string_view COMMAND_CHANNEL = "command";

const QLatin1String POWER_ON("powerOn");
const QLatin1String CHANNELS("channels");
const QLatin1String SUBSYSTEMS("subsystems");
const QLatin1String BATTERY("battery");
const QLatin1String LEVEL("level");
const QLatin1String CHARGE("charge");
const QLatin1String POWER_SOURCE("powerSource");
const QLatin1String TYPE("type");
const QLatin1String STATE("state");
const QLatin1String OUTPUT("output");
const QLatin1String BUS_ONLINE("busOnline");
const QLatin1String CAN_INTERFACE("canInterface");
const QLatin1String ON("on");
const QLatin1String INDEX("index");

// Indexed by the enum values
constexpr std::array<std::string_view, SUBSYSTEM_COUNT> SUBSYSTEM_NAMES
    = {"rems", "rad", "thermal", "arm", "mobility", "power"};
constexpr std::array<std::string_view, 4> LINK_STATE_NAMES
    = {"offline", "online", "warning", "fault"};
constexpr std::array<std::string_view, 4> BATTERY_LEVEL_NAMES
    = {"unknown", "normal", "low", "critical"};
constexpr std::array<std::string_view, 3> POWER_SOURCE_TYPE_NAMES = {"unknown", "rtg", "solar"};

static_assert(static_cast<std::size_t>(LinkState::Fault) + 1 == LINK_STATE_NAMES.size());
static_assert(static_cast<std::size_t>(BatteryLevel::Critical) + 1 == BATTERY_LEVEL_NAMES.size());
static_assert(static_cast<std::size_t>(PowerSourceType::Solar) + 1
              == POWER_SOURCE_TYPE_NAMES.size());
static_assert(static_cast<int>(Subsystem::Power) + 1 == SUBSYSTEM_COUNT);

QLatin1String latin1(std::string_view text)
{
    return QLatin1String(text.data(), static_cast<qsizetype>(text.size()));
}

/// The enum value named @p value in @p names, or std::nullopt.
template <typename Enum, std::size_t N>
std::optional<Enum> fromName(const std::array<std::string_view, N> &names, const QJsonValue &value)
{
    if (!value.isString()) return std::nullopt;
    const QString text = value.toString();
    for (std::size_t i = 0; i < N; ++i)
        if (text == latin1(names[i])) return static_cast<Enum>(i);
    return std::nullopt;
}

QByteArray toJson(const QJsonObject &object)
{
    return QJsonDocument(object).toJson(QJsonDocument::Compact);
}

std::optional<QJsonObject> parseObject(const QByteArray &payload)
{
    const QJsonDocument document = QJsonDocument::fromJson(payload);
    if (!document.isObject()) return std::nullopt;
    return document.object();
}

std::optional<Battery> decodeBattery(const QJsonValue &value)
{
    const QJsonObject object = value.toObject();
    const auto        level  = fromName<BatteryLevel>(BATTERY_LEVEL_NAMES, object.value(LEVEL));
    if (!level) return std::nullopt;

    Battery          battery{*level, std::nullopt};
    const QJsonValue charge = object.value(CHARGE);
    if (charge.isDouble())
        battery.charge = qBound(0, charge.toInt(), 100);
    else if (!charge.isNull())
        return std::nullopt;
    return battery;
}

std::optional<PowerSource> decodePowerSource(const QJsonValue &value)
{
    const QJsonObject object = value.toObject();
    const auto        type = fromName<PowerSourceType>(POWER_SOURCE_TYPE_NAMES, object.value(TYPE));
    const auto        state = fromName<LinkState>(LINK_STATE_NAMES, object.value(STATE));
    if (!type || !state) return std::nullopt;

    PowerSource      source{*type, *state, std::nullopt};
    const QJsonValue output = object.value(OUTPUT);
    if (output.isDouble())
        source.output = qMax(0, output.toInt());
    else if (!output.isNull())
        return std::nullopt;
    return source;
}

/// JSON number, or null when empty.
QJsonValue optionalNumber(const std::optional<int> &value)
{
    return value ? QJsonValue(*value) : QJsonValue();
}

} // namespace

std::string_view toString(Subsystem subsystem)
{
    return SUBSYSTEM_NAMES.at(static_cast<std::size_t>(subsystem));
}

std::string_view toString(LinkState state)
{
    return LINK_STATE_NAMES.at(static_cast<std::size_t>(state));
}

std::string_view toString(BatteryLevel level)
{
    return BATTERY_LEVEL_NAMES.at(static_cast<std::size_t>(level));
}

std::string_view toString(PowerSourceType type)
{
    return POWER_SOURCE_TYPE_NAMES.at(static_cast<std::size_t>(type));
}

std::string stateEndpoint()
{
    return Ipc::endpoint(SERVICE_NAME, STATE_CHANNEL);
}

std::string commandEndpoint()
{
    return Ipc::endpoint(SERVICE_NAME, COMMAND_CHANNEL);
}

QByteArray encode(const SystemState &state)
{
    QJsonArray channels;
    for (bool on : state.channels) channels.append(on);

    QJsonObject subsystems;
    for (int i = 0; i < SUBSYSTEM_COUNT; ++i) {
        const auto subsystem = static_cast<Subsystem>(i);
        subsystems.insert(latin1(toString(subsystem)),
                          latin1(toString(state.subsystem(subsystem))));
    }

    const QJsonObject battery{
        {LEVEL, latin1(toString(state.battery.level))},
        {CHARGE, optionalNumber(state.battery.charge)},
    };

    const QJsonObject powerSource{
        {TYPE, latin1(toString(state.powerSource.type))},
        {STATE, latin1(toString(state.powerSource.state))},
        {OUTPUT, optionalNumber(state.powerSource.output)},
    };

    return toJson({
        {POWER_ON, state.powerOn},
        {CHANNELS, channels},
        {SUBSYSTEMS, subsystems},
        {BATTERY, battery},
        {POWER_SOURCE, powerSource},
        {BUS_ONLINE, state.busOnline},
        {CAN_INTERFACE, state.canInterface},
    });
}

QByteArray encode(const SetPower &command)
{
    return toJson({{ON, command.on}});
}

QByteArray encode(const SetChannel &command)
{
    return toJson({{INDEX, command.index}, {ON, command.on}});
}

std::optional<SystemState> decodeState(const QByteArray &payload)
{
    const auto object = parseObject(payload);
    if (!object) return std::nullopt;

    const QJsonArray channels = object->value(CHANNELS).toArray();
    if (!object->value(POWER_ON).isBool() || channels.size() != CHANNEL_COUNT
        || !object->value(BUS_ONLINE).isBool())
        return std::nullopt;

    SystemState state;
    state.powerOn = object->value(POWER_ON).toBool();
    for (int i = 0; i < CHANNEL_COUNT; ++i) state.channels.at(i) = channels.at(i).toBool();

    const QJsonObject subsystems = object->value(SUBSYSTEMS).toObject();
    for (int i = 0; i < SUBSYSTEM_COUNT; ++i) {
        const auto link = fromName<LinkState>(
            LINK_STATE_NAMES, subsystems.value(latin1(toString(static_cast<Subsystem>(i)))));
        if (!link) return std::nullopt;
        state.subsystems.at(i) = *link;
    }

    const auto battery = decodeBattery(object->value(BATTERY));
    if (!battery) return std::nullopt;
    state.battery = *battery;

    const auto powerSource = decodePowerSource(object->value(POWER_SOURCE));
    if (!powerSource) return std::nullopt;
    state.powerSource = *powerSource;

    state.busOnline    = object->value(BUS_ONLINE).toBool();
    state.canInterface = object->value(CAN_INTERFACE).toString();
    return state;
}

std::optional<SetPower> decodeSetPower(const QByteArray &payload)
{
    const auto object = parseObject(payload);
    if (!object || !object->value(ON).isBool()) return std::nullopt;
    return SetPower{object->value(ON).toBool()};
}

std::optional<SetChannel> decodeSetChannel(const QByteArray &payload)
{
    const auto object = parseObject(payload);
    if (!object || !object->value(INDEX).isDouble() || !object->value(ON).isBool())
        return std::nullopt;
    return SetChannel{object->value(INDEX).toInt(), object->value(ON).toBool()};
}

} // namespace EvH::MasterControl::Api
