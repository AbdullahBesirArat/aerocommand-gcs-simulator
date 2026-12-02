find_package(Catch2 3.8.1 EXACT CONFIG QUIET)
if(NOT Catch2_FOUND)
    if(NOT AEROCOMMAND_FETCH_TEST_DEPENDENCIES)
        message(FATAL_ERROR "Catch2 3.8.1 is required. Install it or enable AEROCOMMAND_FETCH_TEST_DEPENDENCIES.")
    endif()
    include(FetchContent)
    FetchContent_Declare(Catch2
        URL https://codeload.github.com/catchorg/Catch2/tar.gz/refs/tags/v3.8.1
        URL_HASH SHA256=18b3f70ac80fccc340d8c6ff0f339b2ae64944782f8d2fca2bd705cf47cadb79
        TIMEOUT 120
        INACTIVITY_TIMEOUT 30
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
    FetchContent_MakeAvailable(Catch2)
    list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
endif()

add_executable(domain-tests
    unit/vehicle_id_test.cpp
    unit/aircraft_state_test.cpp
    unit/motion_test.cpp
    unit/demo_flight_test.cpp unit/mission_test.cpp unit/mission_route_test.cpp unit/mission_edit_test.cpp)
target_link_libraries(domain-tests PRIVATE AeroCommand::Domain Catch2::Catch2WithMain)
aerocommand_configure_target(domain-tests)
include(Catch)
catch_discover_tests(domain-tests TEST_PREFIX "domain." PROPERTIES LABELS unit)

add_executable(application-tests unit/simulator_demo_test.cpp unit/live_telemetry_test.cpp unit/mission_read_model_test.cpp unit/mission_editor_test.cpp)
target_link_libraries(application-tests PRIVATE AeroCommand::Application AeroCommand::Telemetry Catch2::Catch2WithMain)
aerocommand_configure_target(application-tests)
catch_discover_tests(application-tests TEST_PREFIX "application." PROPERTIES LABELS unit TIMEOUT 10)

add_executable(telemetry-tests unit/telemetry_test.cpp)
target_link_libraries(telemetry-tests PRIVATE AeroCommand::Telemetry Catch2::Catch2WithMain)
aerocommand_configure_target(telemetry-tests)
catch_discover_tests(telemetry-tests TEST_PREFIX "telemetry." PROPERTIES LABELS unit)

add_executable(udp-tests integration/udp_test.cpp)
target_link_libraries(udp-tests PRIVATE AeroCommand::Udp AeroCommand::Telemetry Catch2::Catch2WithMain)
aerocommand_configure_target(udp-tests)
catch_discover_tests(udp-tests TEST_PREFIX "udp." PROPERTIES LABELS integration TIMEOUT 10)

add_executable(mission-document-tests unit/mission_document_test.cpp)
target_link_libraries(mission-document-tests PRIVATE AeroCommand::MissionDocument AeroCommand::Application Catch2::Catch2WithMain)
aerocommand_configure_target(mission-document-tests)
catch_discover_tests(mission-document-tests TEST_PREFIX "document." PROPERTIES LABELS unit TIMEOUT 10)

add_test(NAME simulator.startup COMMAND simulator)
set_tests_properties(simulator.startup PROPERTIES
    PASS_REGULAR_EXPRESSION "Sprint 0 console foundation" TIMEOUT 10 LABELS system)

add_executable(live-udp-tests system/live_telemetry_udp_test.cpp)
target_link_libraries(live-udp-tests PRIVATE AeroCommand::Application AeroCommand::Udp Catch2::Catch2WithMain)
aerocommand_configure_target(live-udp-tests)
catch_discover_tests(live-udp-tests TEST_PREFIX "live-system." PROPERTIES LABELS system TIMEOUT 10)

if(TARGET ground-control)
    qt_standard_project_setup(REQUIRES 6.8)
    find_package(Qt6 6.8 REQUIRED COMPONENTS Test)
    add_executable(local-mission-file-tests integration/local_mission_file_test.cpp)
    target_link_libraries(local-mission-file-tests PRIVATE AeroCommand::LocalMissionFile AeroCommand::Application Catch2::Catch2WithMain)
    aerocommand_configure_target(local-mission-file-tests)
    catch_discover_tests(local-mission-file-tests TEST_PREFIX "mission-file." PROPERTIES LABELS integration TIMEOUT 10)
    add_executable(presentation-tests presentation/capture_writer_test.cpp
        ${PROJECT_SOURCE_DIR}/apps/ground-control/capture_writer.cpp
        presentation/launch_options_test.cpp
        ${PROJECT_SOURCE_DIR}/apps/ground-control/launch_options.cpp
        presentation/telemetry_view_model_test.cpp presentation/scene_frame_test.cpp
        ${PROJECT_SOURCE_DIR}/apps/ground-control/telemetry_view_model.cpp
        ${PROJECT_SOURCE_DIR}/apps/ground-control/telemetry_view_model.hpp)
    target_link_libraries(presentation-tests PRIVATE AeroCommand::Application Qt6::Qml Qt6::Gui Catch2::Catch2WithMain)
    set_target_properties(presentation-tests PROPERTIES AUTOMOC ON)
    target_include_directories(presentation-tests PRIVATE ${PROJECT_SOURCE_DIR}/apps/ground-control)
    aerocommand_configure_target(presentation-tests)
    catch_discover_tests(presentation-tests TEST_PREFIX "presentation." PROPERTIES LABELS unit TIMEOUT 10)
    qt_add_executable(hmi-tests presentation/hmi_test_main.cpp presentation/hmi_test.cpp
        presentation/navigation_view_model_test.cpp presentation/navigation_map_test.cpp
        presentation/mission_view_model_test.cpp presentation/mission_editor_view_model_test.cpp
        presentation/mission_editing_test.cpp presentation/mission_document_test.cpp)
    target_include_directories(hmi-tests PRIVATE ${PROJECT_SOURCE_DIR}/apps/ground-control)
    target_compile_definitions(hmi-tests PRIVATE AEROCOMMAND_HAS_QUICK3D=${AEROCOMMAND_HAS_QUICK3D})
    if(AEROCOMMAND_HAS_QUICK3D)
        set(scene_sources ${AEROCOMMAND_3D_SOURCES})
        set(scene_dependencies QtQuick3D)
        target_sources(hmi-tests PRIVATE presentation/scene_geometry_test.cpp)
        target_include_directories(hmi-tests PRIVATE ${AEROCOMMAND_SCENE_DIR})
        target_link_libraries(hmi-tests PRIVATE Qt6::Quick3D)
    endif()
    # Embed the production QML sources into an isolated test executable.
    foreach(qml_file IN LISTS AEROCOMMAND_QML_FILES)
        get_filename_component(qml_name ${qml_file} NAME)
        set_source_files_properties(${qml_file} PROPERTIES QT_RESOURCE_ALIAS ${qml_name})
    endforeach()
    set_source_files_properties(${PROJECT_SOURCE_DIR}/ui/themes/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
    # Source loading avoids Qt cache-generator ../ paths on Windows; Ground Control
    # still compiles its QML cache and is verified separately by the runtime smoke test.
    qt_add_qml_module(hmi-tests URI AeroCommand VERSION 1.0 NO_CACHEGEN
        DEPENDENCIES QtPositioning QtLocation ${scene_dependencies}
        SOURCES ${PROJECT_SOURCE_DIR}/apps/ground-control/telemetry_view_model.cpp
            ${PROJECT_SOURCE_DIR}/apps/ground-control/telemetry_view_model.hpp
            ${PROJECT_SOURCE_DIR}/apps/ground-control/navigation_view_model.cpp
            ${PROJECT_SOURCE_DIR}/apps/ground-control/navigation_view_model.hpp
            ${PROJECT_SOURCE_DIR}/apps/ground-control/mission_view_model.cpp
            ${PROJECT_SOURCE_DIR}/apps/ground-control/mission_view_model.hpp
            ${PROJECT_SOURCE_DIR}/apps/ground-control/mission_editor_view_model.cpp
            ${PROJECT_SOURCE_DIR}/apps/ground-control/mission_editor_view_model.hpp
            ${PROJECT_SOURCE_DIR}/apps/ground-control/mission_document_view_model.cpp
            ${PROJECT_SOURCE_DIR}/apps/ground-control/mission_document_view_model.hpp
            ${scene_sources}
        QML_FILES ${AEROCOMMAND_QML_FILES})
    target_link_libraries(hmi-tests PRIVATE AeroCommand::Application AeroCommand::Udp AeroCommand::LocalMissionFile Qt6::Quick Qt6::QuickControls2 Qt6::QuickDialogs2 Qt6::Location Qt6::Positioning Qt6::Test Catch2::Catch2)
    aerocommand_configure_target(hmi-tests)
    set(hmi_test_environment "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_FORCE_STDERR_LOGGING=1;AEROCOMMAND_AUDIT_OSM=0")
    if(WIN32 AND DEFINED ENV{WINDIR})
        # Windows offscreen rendering needs an explicit system font directory.
        file(TO_CMAKE_PATH "$ENV{WINDIR}/Fonts" hmi_font_directory)
        list(APPEND hmi_test_environment "QT_QPA_FONTDIR=${hmi_font_directory}")
    endif()
    catch_discover_tests(hmi-tests TEST_PREFIX "hmi." TEST_LIST hmi_test_cases
        PROPERTIES LABELS presentation TIMEOUT 20)
    # Apply the list-valued environment after discovery, avoiding Catch2's
    # flattening of semicolon-separated PROPERTIES values.
    set(hmi_environment_script ${CMAKE_CURRENT_BINARY_DIR}/hmi_test_environment.cmake)
    file(GENERATE OUTPUT ${hmi_environment_script} CONTENT
        "if(hmi_test_cases)\n    set_tests_properties(\${hmi_test_cases} PROPERTIES ENVIRONMENT [==[${hmi_test_environment}]==])\nendif()\n")
    set_property(DIRECTORY APPEND PROPERTY TEST_INCLUDE_FILES ${hmi_environment_script})
    add_test(NAME ground-control.qml-startup COMMAND ground-control --offline-map --smoke-test --listen 127.0.0.1 0)
    set_tests_properties(ground-control.qml-startup PROPERTIES
        ENVIRONMENT "${hmi_test_environment}"
        TIMEOUT 20 LABELS system)
endif()
