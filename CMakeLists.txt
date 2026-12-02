cmake_minimum_required(VERSION 3.24)
project(AeroCommand VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(CTest)
option(AEROCOMMAND_BUILD_GROUND_CONTROL "Build the Qt/QML presentation executable" ON)
option(AEROCOMMAND_ENABLE_QUICK3D "Build the Qt Quick 3D scene (Qt Quick 3D is GPL-3.0-only or commercial)" ON)
option(AEROCOMMAND_ENABLE_CLANG_TIDY "Analyze project C++ targets during compilation" OFF)
option(AEROCOMMAND_FETCH_TEST_DEPENDENCIES "Fetch pinned Catch2 if not installed" ON)

if(AEROCOMMAND_ENABLE_CLANG_TIDY)
    find_program(AEROCOMMAND_CLANG_TIDY NAMES clang-tidy REQUIRED)
endif()

function(aerocommand_configure_target target)
    target_compile_features(${target} PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive-)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
    endif()
    if(AEROCOMMAND_ENABLE_CLANG_TIDY)
        set_target_properties(${target} PROPERTIES CXX_CLANG_TIDY "${AEROCOMMAND_CLANG_TIDY}")
    endif()
endfunction()

add_subdirectory(src/domain)
add_subdirectory(src/telemetry)
add_subdirectory(src/communication)
add_subdirectory(src/application)
add_subdirectory(src/infrastructure)
add_subdirectory(apps/simulator)

set(AEROCOMMAND_HAS_QUICK3D 0)
set(AEROCOMMAND_SCENE_DIR ${PROJECT_SOURCE_DIR}/apps/ground-control/scene3d)
set(AEROCOMMAND_3D_SOURCES
    ${AEROCOMMAND_SCENE_DIR}/mesh.hpp
    ${AEROCOMMAND_SCENE_DIR}/procedural_uav_geometry.hpp
    ${AEROCOMMAND_SCENE_DIR}/procedural_uav_geometry.cpp
    ${AEROCOMMAND_SCENE_DIR}/terrain_geometry.hpp
    ${AEROCOMMAND_SCENE_DIR}/terrain_geometry.cpp
    ${AEROCOMMAND_SCENE_DIR}/synthetic_ground.hpp
    ${AEROCOMMAND_SCENE_DIR}/synthetic_ground.cpp
    ${AEROCOMMAND_SCENE_DIR}/polyline_geometry.hpp
    ${AEROCOMMAND_SCENE_DIR}/polyline_geometry.cpp
    ${AEROCOMMAND_SCENE_DIR}/scene_frame.hpp
    ${AEROCOMMAND_SCENE_DIR}/scene_frame.cpp
    ${AEROCOMMAND_SCENE_DIR}/scene_frame_math.hpp)
set(AEROCOMMAND_QML_3D_FILES
    ${PROJECT_SOURCE_DIR}/ui/scene3d/UavScene3D.qml
    ${PROJECT_SOURCE_DIR}/ui/scene3d/SyntheticCameraInset.qml)

if(AEROCOMMAND_BUILD_GROUND_CONTROL)
    find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 QuickDialogs2 Location Positioning)
    message(STATUS "AeroCommand Qt ${Qt6_VERSION}: ${Qt6_DIR}")
    if(AEROCOMMAND_ENABLE_QUICK3D)
        find_package(Qt6 6.8 QUIET COMPONENTS Quick3D)
        if(TARGET Qt6::Quick3D)
            set(AEROCOMMAND_HAS_QUICK3D 1)
        else()
            message(STATUS "Qt Quick 3D unavailable; building the 2D cockpit")
        endif()
    endif()
    add_subdirectory(apps/ground-control)
endif()
set(AEROCOMMAND_HAS_QUICK3D ${AEROCOMMAND_HAS_QUICK3D} CACHE INTERNAL "AeroCommand Quick 3D availability")
message(STATUS "AEROCOMMAND_HAS_QUICK3D=${AEROCOMMAND_HAS_QUICK3D}")

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

find_program(AEROCOMMAND_CLANG_FORMAT NAMES clang-format)
if(AEROCOMMAND_CLANG_FORMAT)
    set(format_sources
        ${PROJECT_SOURCE_DIR}/apps/ground-control/capture_writer.cpp
        ${PROJECT_SOURCE_DIR}/apps/ground-control/capture_writer.hpp
        ${PROJECT_SOURCE_DIR}/tests/presentation/capture_writer_test.cpp
        ${PROJECT_SOURCE_DIR}/apps/ground-control/frame_capture.cpp
        ${PROJECT_SOURCE_DIR}/apps/ground-control/frame_capture.hpp
        ${PROJECT_SOURCE_DIR}/apps/ground-control/launch_options.hpp
        ${PROJECT_SOURCE_DIR}/apps/ground-control/launch_options.cpp
        ${PROJECT_SOURCE_DIR}/tests/presentation/launch_options_test.cpp
        ${AEROCOMMAND_3D_SOURCES}
        ${PROJECT_SOURCE_DIR}/tests/presentation/scene_frame_test.cpp
        ${PROJECT_SOURCE_DIR}/tests/presentation/scene_geometry_test.cpp
        ${PROJECT_SOURCE_DIR}/apps/ground-control/main.cpp
        ${PROJECT_SOURCE_DIR}/apps/simulator/main.cpp
        ${PROJECT_SOURCE_DIR}/src/domain/include/aerocommand/domain/vehicle_id.hpp
        ${PROJECT_SOURCE_DIR}/src/domain/include/aerocommand/domain/aircraft_state.hpp
        ${PROJECT_SOURCE_DIR}/src/domain/include/aerocommand/domain/motion.hpp
        ${PROJECT_SOURCE_DIR}/src/domain/include/aerocommand/domain/demo_flight.hpp
        ${PROJECT_SOURCE_DIR}/src/domain/aircraft_state.cpp
        ${PROJECT_SOURCE_DIR}/src/domain/motion.cpp
        ${PROJECT_SOURCE_DIR}/src/domain/demo_flight.cpp
        ${PROJECT_SOURCE_DIR}/src/application/include/aerocommand/application/simulator_demo.hpp
        ${PROJECT_SOURCE_DIR}/src/application/simulator_demo.cpp
        ${PROJECT_SOURCE_DIR}/tests/unit/vehicle_id_test.cpp
        ${PROJECT_SOURCE_DIR}/tests/unit/aircraft_state_test.cpp
        ${PROJECT_SOURCE_DIR}/tests/unit/motion_test.cpp
        ${PROJECT_SOURCE_DIR}/tests/unit/demo_flight_test.cpp
        ${PROJECT_SOURCE_DIR}/tests/unit/simulator_demo_test.cpp
        ${PROJECT_SOURCE_DIR}/tests/unit/test_aircraft_id.hpp
        ${PROJECT_SOURCE_DIR}/src/telemetry/telemetry.cpp
        ${PROJECT_SOURCE_DIR}/src/telemetry/include/aerocommand/telemetry/telemetry.hpp
        ${PROJECT_SOURCE_DIR}/src/communication/udp.cpp
        ${PROJECT_SOURCE_DIR}/src/communication/include/aerocommand/communication/udp.hpp
        ${PROJECT_SOURCE_DIR}/src/communication/include/aerocommand/communication/datagram_sink.hpp
        ${PROJECT_SOURCE_DIR}/tests/unit/telemetry_test.cpp
        ${PROJECT_SOURCE_DIR}/tests/integration/udp_test.cpp
        ${PROJECT_SOURCE_DIR}/src/communication/include/aerocommand/communication/datagram_source.hpp
        ${PROJECT_SOURCE_DIR}/src/application/include/aerocommand/application/live_telemetry.hpp
        ${PROJECT_SOURCE_DIR}/src/application/live_telemetry.cpp
        ${PROJECT_SOURCE_DIR}/apps/ground-control/telemetry_view_model.hpp
        ${PROJECT_SOURCE_DIR}/apps/ground-control/telemetry_view_model.cpp
        ${PROJECT_SOURCE_DIR}/tests/unit/live_telemetry_test.cpp
        ${PROJECT_SOURCE_DIR}/tests/presentation/telemetry_view_model_test.cpp
        ${PROJECT_SOURCE_DIR}/tests/system/live_telemetry_udp_test.cpp
        ${PROJECT_SOURCE_DIR}/tests/presentation/hmi_test.cpp
        ${PROJECT_SOURCE_DIR}/tests/presentation/hmi_test_main.cpp
        ${PROJECT_SOURCE_DIR}/apps/ground-control/navigation_view_model.hpp
        ${PROJECT_SOURCE_DIR}/apps/ground-control/navigation_view_model.cpp
        ${PROJECT_SOURCE_DIR}/tests/presentation/navigation_view_model_test.cpp
        ${PROJECT_SOURCE_DIR}/tests/presentation/navigation_map_test.cpp
        ${PROJECT_SOURCE_DIR}/src/domain/include/aerocommand/domain/geodesy.hpp
        ${PROJECT_SOURCE_DIR}/src/domain/include/aerocommand/domain/mission.hpp
        ${PROJECT_SOURCE_DIR}/src/domain/include/aerocommand/domain/mission_route.hpp
        ${PROJECT_SOURCE_DIR}/src/domain/mission.cpp
        ${PROJECT_SOURCE_DIR}/src/domain/mission_route.cpp
        ${PROJECT_SOURCE_DIR}/src/application/include/aerocommand/application/mission_read_model.hpp
        ${PROJECT_SOURCE_DIR}/src/application/mission_read_model.cpp
        ${PROJECT_SOURCE_DIR}/apps/ground-control/mission_view_model.hpp
        ${PROJECT_SOURCE_DIR}/apps/ground-control/mission_view_model.cpp
        ${PROJECT_SOURCE_DIR}/tests/unit/test_mission.hpp
        ${PROJECT_SOURCE_DIR}/tests/unit/mission_test.cpp
        ${PROJECT_SOURCE_DIR}/tests/unit/mission_route_test.cpp
        ${PROJECT_SOURCE_DIR}/tests/unit/mission_read_model_test.cpp
        ${PROJECT_SOURCE_DIR}/tests/presentation/mission_view_model_test.cpp
        ${PROJECT_SOURCE_DIR}/src/domain/include/aerocommand/domain/validation_error.hpp
        ${PROJECT_SOURCE_DIR}/src/application/include/aerocommand/application/mission_editor.hpp
        ${PROJECT_SOURCE_DIR}/src/application/mission_editor.cpp
        ${PROJECT_SOURCE_DIR}/apps/ground-control/mission_editor_view_model.hpp
        ${PROJECT_SOURCE_DIR}/apps/ground-control/mission_editor_view_model.cpp
        ${PROJECT_SOURCE_DIR}/tests/unit/mission_edit_test.cpp
        ${PROJECT_SOURCE_DIR}/tests/unit/mission_editor_test.cpp
        ${PROJECT_SOURCE_DIR}/tests/presentation/mission_editor_view_model_test.cpp
        ${PROJECT_SOURCE_DIR}/tests/presentation/mission_editing_test.cpp
        ${PROJECT_SOURCE_DIR}/src/infrastructure/include/aerocommand/infrastructure/mission_document.hpp
        ${PROJECT_SOURCE_DIR}/src/infrastructure/include/aerocommand/infrastructure/local_mission_file.hpp
        ${PROJECT_SOURCE_DIR}/src/infrastructure/mission_document.cpp
        ${PROJECT_SOURCE_DIR}/src/infrastructure/local_mission_file.cpp
        ${PROJECT_SOURCE_DIR}/apps/ground-control/mission_document_view_model.hpp
        ${PROJECT_SOURCE_DIR}/apps/ground-control/mission_document_view_model.cpp
        ${PROJECT_SOURCE_DIR}/tests/unit/mission_document_test.cpp
        ${PROJECT_SOURCE_DIR}/tests/integration/local_mission_file_test.cpp
        ${PROJECT_SOURCE_DIR}/tests/presentation/mission_document_test.cpp)
    add_custom_target(format
        COMMAND ${AEROCOMMAND_CLANG_FORMAT} -i ${format_sources} VERBATIM)
    add_custom_target(format-check
        COMMAND ${AEROCOMMAND_CLANG_FORMAT} --dry-run --Werror ${format_sources} VERBATIM)
else()
    message(STATUS "clang-format not found; format targets unavailable")
endif()
