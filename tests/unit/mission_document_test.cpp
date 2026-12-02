#include "test_mission.hpp"
#include <aerocommand/application/mission_editor.hpp>
#include <aerocommand/infrastructure/mission_document.hpp>
#include <catch2/catch_test_macros.hpp>
#include <limits>
#include <locale>

namespace {
using namespace aerocommand;
using Error = infrastructure::MissionDocumentError;
const std::string golden = R"({
  "format": "AeroCommandMission",
  "schemaVersion": 1,
  "mission": {
    "id": 1,
    "name": "Golden Route",
    "waypoints": [
      {
        "id": 101,
        "latitudeDeg": 39.0,
        "longitudeDeg": 32.0,
        "altitudeM": 40.0,
        "targetSpeedMps": 15.0,
        "action": "pass"
      }
    ]
  }
}
)";
domain::Mission example() {
    return {test_mission_id(),
            "Golden Route",
            {{test_waypoint_id(101), {39, 32, 40}, 15, domain::WaypointAction::Pass}}};
}
std::string encoded(const domain::Mission &mission) {
    const auto result = infrastructure::encode_mission_document(mission);
    REQUIRE(std::holds_alternative<std::string>(result));
    return std::get<std::string>(result);
}
void rejects(const std::string &bytes, Error expected) {
    const auto result = infrastructure::decode_mission_document(bytes);
    REQUIRE(std::holds_alternative<Error>(result));
    CHECK(std::get<Error>(result) == expected);
}
std::string changed(const std::string &from, const std::string &to) {
    auto result = golden;
    const auto position = result.find(from);
    REQUIRE(position != std::string::npos);
    result.replace(position, from.size(), to);
    return result;
}
void roundtrip(const domain::Mission &mission) {
    const auto bytes = encoded(mission);
    CHECK(bytes.size() < infrastructure::maximum_mission_document_bytes);
    const auto result = infrastructure::decode_mission_document(bytes);
    REQUIRE(std::holds_alternative<domain::Mission>(result));
    CHECK(std::get<domain::Mission>(result) == mission);
}
} // namespace
TEST_CASE("V1 golden bytes and repeated exports are deterministic") {
    CHECK(encoded(example()) == golden);
    for (int iteration = 0; iteration < 5; ++iteration)
        CHECK(encoded(example()) == golden);
}
TEST_CASE("V1 round trips empty single demo and full width identifiers") {
    roundtrip({test_mission_id(), "Empty", {}});
    roundtrip(example());
    roundtrip(application::demonstration_mission_definition());
    roundtrip({test_mission_id(UINT32_MAX),
               "Maximum",
               {{test_waypoint_id(UINT32_MAX), {0, 0, 0}, 0, domain::WaypointAction::Hold}}});
}
TEST_CASE("V1 preserves UTF8 bytes and rejects malformed and overlong UTF8") {
    roundtrip(example().with_name("Rota \xc4\xb0stanbul \xe2\x9c\x93"));
    for (const auto &bad :
         {std::string{"\xff"}, std::string{"\xc0\xaf"}, std::string{"\xed\xa0\x80"},
          std::string{"\xe2\x82"}, std::string{"\xe2\x28\xa1"}, std::string{"\x80"}}) {
        rejects(changed("Golden Route", bad), Error::InvalidUtf8);
        CHECK(std::get<Error>(infrastructure::encode_mission_document(example().with_name(bad))) ==
              Error::InvalidUtf8);
    }
    rejects(changed("Golden Route", std::string(81, 'a')), Error::InvalidMission);
    rejects(changed("Golden Route", std::string(40, 'a') + "\xc4\xb0" + std::string(39, 'a')),
            Error::InvalidMission);
}
TEST_CASE("V1 double precision dateline tiny values and negative zero round trip") {
    roundtrip({test_mission_id(),
               "Precision",
               {{test_waypoint_id(1),
                 {39.12345678901234, -179.99999999912345, 42.123456789},
                 15.987654321,
                 domain::WaypointAction::Pass},
                {test_waypoint_id(2), {1e-200, 180, -0.0}, 0, domain::WaypointAction::Hold},
                {test_waypoint_id(3), {-0.0, -180, 0}, 0, domain::WaypointAction::Pass}}});
    const auto decoded = infrastructure::decode_mission_document(changed("32.0", "180.0"));
    REQUIRE(std::holds_alternative<domain::Mission>(decoded));
    CHECK(std::get<domain::Mission>(decoded).waypoints()[0].position().longitude_degrees() == -180);
    CHECK(encoded(std::get<domain::Mission>(decoded)).find("\"longitudeDeg\": -180.0") !=
          std::string::npos);
}
TEST_CASE("V1 rejects malformed JSON comments extensions and wrong root shapes") {
    for (const auto &bytes :
         {"", "  \n", "{", "{} trailing", "// comment\n{}", "{\"a\":1,}", "{\"a\":/*x*/1}"})
        rejects(bytes, Error::InvalidJson);
    for (const auto &bytes : {"[]", "\"root\"", "null", "true", "1"})
        rejects(bytes, Error::InvalidRoot);
}
TEST_CASE("V1 requires exact format marker and integer schema version") {
    rejects(changed("\"format\": \"AeroCommandMission\",", ""), Error::MissingField);
    rejects(changed("\"AeroCommandMission\"", "\"Other\""), Error::InvalidFormat);
    rejects(changed("\"AeroCommandMission\"", "1"), Error::InvalidFormat);
    rejects(changed("\"schemaVersion\": 1,", ""), Error::MissingField);
    for (const auto &value : {"\"1\"", "1.0", "1.00", "true", "null", "-1"})
        rejects(changed("\"schemaVersion\": 1", "\"schemaVersion\": " + std::string{value}),
                Error::InvalidFieldType);
    for (const auto &value : {"0", "2", "999", "18446744073709551615"})
        rejects(changed("\"schemaVersion\": 1", "\"schemaVersion\": " + std::string{value}),
                Error::UnsupportedSchemaVersion);
}
TEST_CASE("V1 rejects unknown and missing fields at every object level") {
    for (const auto &field : {"\"id\": 1,", "\"name\": \"Golden Route\",", "\"waypoints\": ["}) {
        if (std::string{field} == "\"waypoints\": [")
            rejects(changed(field, "\"missing\": ["), Error::MissingField);
        else
            rejects(changed(field, ""), Error::MissingField);
    }
    rejects(changed("\"mission\": {", "\"extra\": 0, \"mission\": {"), Error::UnknownField);
    rejects(changed("\"id\": 1,", "\"extra\": 0, \"id\": 1,"), Error::UnknownField);
    rejects(changed("\"id\": 101,", "\"extra\": 0, \"id\": 101,"), Error::UnknownField);
    for (const auto &name :
         {"id", "latitudeDeg", "longitudeDeg", "altitudeM", "targetSpeedMps", "action"})
        rejects(
            changed("\"" + std::string{name} + "\": " + (std::string{name} == "id" ? "101" : ""),
                    std::string{"\"typo\": "} + (std::string{name} == "id" ? "101" : "")),
            Error::MissingField);
    rejects(R"({"format":"AeroCommandMission","schemaVersion":1})", Error::MissingField);
    rejects(R"({"format":"AeroCommandMission","schemaVersion":1,"mission":[]})",
            Error::InvalidFieldType);
    rejects(
        R"({"format":"AeroCommandMission","schemaVersion":1,"mission":{"id":1,"name":"Test","waypoints":{}}})",
        Error::InvalidFieldType);
}
TEST_CASE("V1 duplicate decoded JSON keys never use last value wins") {
    rejects(changed("\"schemaVersion\": 1,", "\"schemaVersion\": 1, \"schemaVersion\": 999,"),
            Error::DuplicateKey);
    rejects(
        changed("\"name\": \"Golden Route\",", "\"name\": \"Golden Route\", \"name\": \"Other\","),
        Error::DuplicateKey);
    rejects(changed("\"id\": 101,", "\"id\": 101, \"id\": 102,"), Error::DuplicateKey);
    rejects(changed("\"id\": 101,", "\"id\": 101, \"\\u0069d\": 102,"), Error::DuplicateKey);
    rejects(changed("\"schemaVersion\": 1,",
                    "\"schemaVersion\": 1, \"schemaVersion\": 1, \"schemaVersion\": 1,"),
            Error::DuplicateKey);
    rejects(changed("\"name\": \"Golden Route\",",
                    "\"name\": \"Golden Route\", \"\\u006eame\": \"Other\","),
            Error::DuplicateKey);
    auto points = example().waypoints();
    points.emplace_back(test_waypoint_id(102), domain::GeoPosition{40, 33, 50}, 20,
                        domain::WaypointAction::Hold);
    const domain::Mission two{test_mission_id(), "Separate objects", points};
    roundtrip(two); // Identical field names in separate objects are legitimate.
    auto later = encoded(two);
    later.insert(later.find("\"id\": 102,"), "\"id\": 103, ");
    rejects(later, Error::DuplicateKey);
}
TEST_CASE("V1 field shapes and future schemas fail without implicit defaults") {
    rejects(changed("\"name\": \"Golden Route\"", "\"name\": 1"), Error::InvalidFieldType);
    rejects(
        R"({"format":"AeroCommandMission","schemaVersion":1,"mission":{"id":1,"name":"Test","waypoints":[false]}})",
        Error::InvalidFieldType);
    rejects(R"({"format":"AeroCommandMission","schemaVersion":2,"futureData":{}})",
            Error::UnsupportedSchemaVersion);
    rejects(changed("Golden Route", "bad\\uD800"), Error::InvalidJson);
    rejects(changed("15.0", "\"15,5\""), Error::InvalidFieldType);
}
TEST_CASE("V1 IDs never narrow or accept floating string or boolean values") {
    for (const auto &prefix : {"\"id\": 1,", "\"id\": 101,"}) {
        for (const auto &value : {"-1", "1.5", "1.0", "\"1\"", "true", "null"})
            rejects(changed(prefix, "\"id\": " + std::string{value} + ","),
                    Error::InvalidFieldType);
        for (const auto &value : {"0", "4294967296"})
            rejects(changed(prefix, "\"id\": " + std::string{value} + ","), Error::InvalidMission);
    }
    for (const auto &value : {"1e309", "-1e309", "1e9999"})
        rejects(changed("39.0", value), Error::InvalidJson);
    for (const auto &field : {"39.0", "32.0", "40.0", "15.0"}) {
        for (const auto &value : {"\"39\"", "true", "null"})
            rejects(changed(field, value), Error::InvalidFieldType);
        auto integers = golden;
        integers.replace(integers.find(field), std::string{field}.size(),
                         std::string{field}.substr(0, 2));
        const auto result = infrastructure::decode_mission_document(integers);
        REQUIRE(std::holds_alternative<domain::Mission>(result));
        CHECK(std::get<domain::Mission>(result) == example());
    }
}
TEST_CASE(
    "V1 Domain authority rejects invalid mission names coordinates physical fields and action") {
    for (const auto &name : {"", "   ", "bad\\nname", "bad\\u007fname"})
        rejects(changed("Golden Route", name), Error::InvalidMission);
    for (const auto &[field, value] :
         std::vector<std::pair<std::string, std::string>>{{"39.0", "91"},
                                                          {"32.0", "181"},
                                                          {"40.0", "-1"},
                                                          {"40.0", "10001"},
                                                          {"15.0", "-1"},
                                                          {"15.0", "101"}})
        rejects(changed(field, value), Error::InvalidMission);
    for (const auto &value :
         {"\"PASS\"", "\"Pass\"", "\"HOLD\"", "\"hold \"", "\" pass\"", "\"unknown\""})
        rejects(changed("\"pass\"", value), Error::InvalidMission);
    for (const auto &value : {"0", "1", "true", "null"})
        rejects(changed("\"pass\"", value), Error::InvalidFieldType);
    auto duplicate = example().waypoints();
    duplicate.push_back(duplicate.front());
    auto bytes = golden;
    auto point =
        golden.substr(golden.find("      {"), golden.find("      }") - golden.find("      {") + 7);
    bytes.insert(bytes.find("\n    ]"), ",\n" + point);
    rejects(bytes, Error::InvalidMission);
}
TEST_CASE("V1 maximum 256 waypoints retains fields order and route while 257 fails") {
    std::vector<domain::Waypoint> points;
    for (std::uint32_t id = 1; id <= 256; ++id)
        points.emplace_back(
            test_waypoint_id(id),
            domain::GeoPosition{39 + id / 100000.0, 32 - id / 100000.0, static_cast<double>(id)},
            id / 10.0, id % 2 == 0 ? domain::WaypointAction::Pass : domain::WaypointAction::Hold);
    domain::Mission mission{test_mission_id(), "Maximum", points};
    roundtrip(mission);
    const auto decoded = infrastructure::decode_mission_document(encoded(mission));
    CHECK(
        application::MissionReadModel{std::get<domain::Mission>(decoded)}.total_distance_meters() ==
        application::MissionReadModel{mission}.total_distance_meters());
    auto bytes = encoded(mission);
    const auto point =
        golden.substr(golden.find("      {"), golden.find("      }") - golden.find("      {") + 7);
    // Make the added ID distinct so capacity, rather than duplicate identity, is the failure.
    auto extra = point;
    extra.replace(extra.find("101"), 3, "257");
    bytes.insert(bytes.find("\n    ]"), ",\n" + extra);
    rejects(bytes, Error::WaypointLimitExceeded);
}
TEST_CASE("V1 codec bounds document bytes and parser nesting") {
    rejects(std::string(infrastructure::maximum_mission_document_bytes + 1, ' '),
            Error::DocumentTooLarge);
    rejects(std::string(infrastructure::maximum_mission_document_bytes, ' '), Error::InvalidJson);
    rejects(std::string(20, '[') + "0" + std::string(20, ']'), Error::NestingLimitExceeded);
}
TEST_CASE("V1 accepts valid padded documents through the exact byte limit") {
    for (const auto size : {infrastructure::maximum_mission_document_bytes - 1,
                            infrastructure::maximum_mission_document_bytes}) {
        auto padded = golden;
        padded.resize(size, ' ');
        const auto result = infrastructure::decode_mission_document(padded);
        REQUIRE(std::holds_alternative<domain::Mission>(result));
        CHECK(std::get<domain::Mission>(result) == example());
    }
    auto oversized = golden;
    oversized.resize(infrastructure::maximum_mission_document_bytes + 1, ' ');
    rejects(oversized, Error::DocumentTooLarge);
    rejects(changed("15.0", "15,5"), Error::InvalidJson);
}
TEST_CASE("V1 export stays decimal point under comma C++ locale") {
    struct Comma : std::numpunct<char> {
        char do_decimal_point() const override { return ','; }
    };
    struct Restore {
        std::locale before{std::locale()};
        ~Restore() { std::locale::global(before); }
    } restore;
    std::locale::global(std::locale(std::locale::classic(), new Comma));
    CHECK(encoded(example()) == golden);
    roundtrip(example());
}
TEST_CASE("Imported decoded value becomes new baseline while exporting does not clean edits") {
    application::MissionEditor editor{application::demonstration_mission_definition()};
    REQUIRE(editor.rename_mission("Dirty").success());
    const auto exported = encoded(editor.current());
    CHECK(editor.is_dirty());
    auto decoded = infrastructure::decode_mission_document(exported);
    REQUIRE(std::holds_alternative<domain::Mission>(decoded));
    REQUIRE(editor.replace_baseline(std::get<domain::Mission>(decoded)).success());
    CHECK(!editor.is_dirty());
    REQUIRE(editor.rename_mission("Changed again").success());
    REQUIRE(editor.revert().success());
    CHECK(editor.current() == std::get<domain::Mission>(decoded));
}
