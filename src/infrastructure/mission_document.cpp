#include <aerocommand/domain/validation_error.hpp>
#include <aerocommand/infrastructure/mission_document.hpp>
#include <cmath>
#include <limits>
#include <nlohmann/json.hpp>
#include <set>
#include <utility>

namespace aerocommand::infrastructure {
namespace {
using Json = nlohmann::json;
using Error = MissionDocumentError;
struct DocumentFailure {
    Error code;
};
struct MissionDocumentWaypointV1 {
    std::uint32_t id;
    double latitude, longitude, altitude, speed;
    domain::WaypointAction action;
};
struct MissionDocumentV1 {
    std::uint32_t id;
    std::string name;
    std::vector<MissionDocumentWaypointV1> waypoints;
};
void fields(const Json &object, std::initializer_list<std::string_view> names) {
    if (!object.is_object())
        throw DocumentFailure{Error::InvalidFieldType};
    for (const auto name : names)
        if (!object.contains(name))
            throw DocumentFailure{Error::MissingField};
    if (object.size() != names.size())
        throw DocumentFailure{Error::UnknownField};
}
std::uint32_t identifier(const Json &value) {
    if (!value.is_number_unsigned())
        throw DocumentFailure{Error::InvalidFieldType};
    const auto number = value.get<std::uint64_t>();
    if (number == 0 || number > std::numeric_limits<std::uint32_t>::max())
        throw DocumentFailure{Error::InvalidMission};
    return static_cast<std::uint32_t>(number);
}
double numeric(const Json &value) {
    if (!value.is_number())
        throw DocumentFailure{Error::InvalidFieldType};
    const auto number = value.get<double>();
    if (!std::isfinite(number))
        throw DocumentFailure{Error::InvalidMission};
    return number;
}
domain::WaypointAction action(const Json &value) {
    if (!value.is_string())
        throw DocumentFailure{Error::InvalidFieldType};
    const auto &text = value.get_ref<const std::string &>();
    if (text == "pass")
        return domain::WaypointAction::Pass;
    if (text == "hold")
        return domain::WaypointAction::Hold;
    throw DocumentFailure{Error::InvalidMission};
}
bool valid_utf8(std::string_view bytes) {
    // The JSON library's strict string encoder validates raw UTF-8, including overlongs/surrogates.
    try {
        (void)Json(std::string{bytes}).dump();
        return true;
    } catch (const Json::type_error &) {
        return false;
    }
}
MissionDocumentV1 document(const Json &root) {
    if (!root.is_object())
        throw DocumentFailure{Error::InvalidRoot};
    if (!root.contains("format") || !root.contains("schemaVersion"))
        throw DocumentFailure{Error::MissingField};
    if (!root.at("format").is_string() || root.at("format") != "AeroCommandMission")
        throw DocumentFailure{Error::InvalidFormat};
    const auto &version = root.at("schemaVersion");
    if (!version.is_number_unsigned())
        throw DocumentFailure{Error::InvalidFieldType};
    if (version != 1)
        throw DocumentFailure{Error::UnsupportedSchemaVersion};
    fields(root, {"format", "schemaVersion", "mission"});
    const auto &mission = root.at("mission");
    fields(mission, {"id", "name", "waypoints"});
    if (!mission.at("name").is_string() || !mission.at("waypoints").is_array())
        throw DocumentFailure{Error::InvalidFieldType};
    MissionDocumentV1 result{
        identifier(mission.at("id")), mission.at("name").get<std::string>(), {}};
    for (const auto &point : mission.at("waypoints")) {
        fields(point,
               {"id", "latitudeDeg", "longitudeDeg", "altitudeM", "targetSpeedMps", "action"});
        result.waypoints.push_back(
            {identifier(point.at("id")), numeric(point.at("latitudeDeg")),
             numeric(point.at("longitudeDeg")), numeric(point.at("altitudeM")),
             numeric(point.at("targetSpeedMps")), action(point.at("action"))});
    }
    return result;
}
} // namespace
MissionDecodeResult decode_mission_document(std::string_view bytes) {
    if (bytes.size() > maximum_mission_document_bytes)
        return Error::DocumentTooLarge;
    if (!valid_utf8(bytes))
        return Error::InvalidUtf8;
    try {
        std::vector<std::set<std::string>> keys;
        const auto callback = [&](int depth, Json::parse_event_t event, Json &value) {
            if (depth >= 8)
                throw DocumentFailure{Error::NestingLimitExceeded};
            if (event == Json::parse_event_t::object_start)
                keys.emplace_back();
            if (event == Json::parse_event_t::key &&
                !keys.back().insert(value.get<std::string>()).second)
                throw DocumentFailure{Error::DuplicateKey};
            if (event == Json::parse_event_t::object_end)
                keys.pop_back();
            return true;
        };
        const auto dto = document(Json::parse(bytes.begin(), bytes.end(), callback));
        std::vector<domain::Waypoint> points;
        points.reserve(dto.waypoints.size());
        for (const auto &point : dto.waypoints) {
            const auto id = domain::WaypointId::from_value(point.id);
            if (!id)
                return Error::InvalidMission;
            points.emplace_back(
                *id, domain::GeoPosition{point.latitude, point.longitude, point.altitude},
                point.speed, point.action);
        }
        const auto id = domain::MissionId::from_value(dto.id);
        if (!id)
            return Error::InvalidMission;
        return domain::Mission{*id, dto.name, std::move(points)};
    } catch (const DocumentFailure &failure) {
        return failure.code;
    } catch (const domain::ValidationError &error) {
        return error.code() == domain::ValidationErrorCode::WaypointLimitReached
                   ? Error::WaypointLimitExceeded
                   : Error::InvalidMission;
    } catch (const Json::exception &) {
        return Error::InvalidJson;
    }
}
MissionEncodeResult encode_mission_document(const domain::Mission &mission) {
    using Ordered = nlohmann::ordered_json;
    try {
        Ordered points = Ordered::array();
        for (const auto &point : mission.waypoints()) {
            const auto &position = point.position();
            points.push_back(
                {{"id", point.id().value()},
                 {"latitudeDeg", position.latitude_degrees()},
                 {"longitudeDeg", position.longitude_degrees()},
                 {"altitudeM", position.altitude_meters()},
                 {"targetSpeedMps", point.target_speed_mps()},
                 {"action", point.action() == domain::WaypointAction::Pass ? "pass" : "hold"}});
        }
        Ordered root{{"format", "AeroCommandMission"},
                     {"schemaVersion", 1},
                     {"mission",
                      {{"id", mission.id().value()},
                       {"name", mission.name()},
                       {"waypoints", std::move(points)}}}};
        auto bytes = root.dump(2) + '\n';
        if (bytes.size() > maximum_mission_document_bytes)
            return Error::DocumentTooLarge;
        return bytes;
    } catch (const Ordered::type_error &) {
        return Error::InvalidUtf8;
    }
}
} // namespace aerocommand::infrastructure
