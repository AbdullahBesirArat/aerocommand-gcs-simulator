qt_standard_project_setup(REQUIRES 6.8)
qt_add_executable(ground-control main.cpp launch_options.cpp frame_capture.cpp frame_capture.hpp capture_writer.cpp capture_writer.hpp)
set_target_properties(ground-control PROPERTIES WIN32_EXECUTABLE TRUE)
set(AEROCOMMAND_QML_FILES
    ${PROJECT_SOURCE_DIR}/ui/screens/Main.qml
    ${PROJECT_SOURCE_DIR}/ui/components/CenterCanvas.qml
    ${PROJECT_SOURCE_DIR}/ui/components/SyntheticTopView.qml
    ${PROJECT_SOURCE_DIR}/ui/components/TelemetryPane.qml
    ${PROJECT_SOURCE_DIR}/ui/components/EventTimeline.qml
    ${PROJECT_SOURCE_DIR}/ui/maps/SyntheticBackdrop.qml
    ${PROJECT_SOURCE_DIR}/ui/components/TelemetryCard.qml
    ${PROJECT_SOURCE_DIR}/ui/components/StatusBadge.qml
    ${PROJECT_SOURCE_DIR}/ui/components/ValueReadout.qml
    ${PROJECT_SOURCE_DIR}/ui/instruments/ArtificialHorizon.qml
    ${PROJECT_SOURCE_DIR}/ui/instruments/HeadingIndicator.qml
    ${PROJECT_SOURCE_DIR}/ui/instruments/Altimeter.qml
    ${PROJECT_SOURCE_DIR}/ui/instruments/AirspeedIndicator.qml
    ${PROJECT_SOURCE_DIR}/ui/instruments/VerticalSpeedIndicator.qml
    ${PROJECT_SOURCE_DIR}/ui/instruments/BatteryIndicator.qml
    ${PROJECT_SOURCE_DIR}/ui/instruments/GpsIndicator.qml
    ${PROJECT_SOURCE_DIR}/ui/themes/Theme.qml
    ${PROJECT_SOURCE_DIR}/ui/maps/NavigationMap.qml
    ${PROJECT_SOURCE_DIR}/ui/maps/AircraftMarker.qml
    ${PROJECT_SOURCE_DIR}/ui/maps/OriginMarker.qml
    ${PROJECT_SOURCE_DIR}/ui/maps/WaypointMarker.qml
    ${PROJECT_SOURCE_DIR}/ui/components/MissionSummary.qml
    ${PROJECT_SOURCE_DIR}/ui/components/MissionField.qml
    ${PROJECT_SOURCE_DIR}/ui/components/MissionEditorPanel.qml
    ${PROJECT_SOURCE_DIR}/ui/components/MissionDocumentControls.qml)
if(AEROCOMMAND_HAS_QUICK3D)
    list(APPEND AEROCOMMAND_QML_FILES ${AEROCOMMAND_QML_3D_FILES})
    set(scene_sources ${AEROCOMMAND_3D_SOURCES})
    set(scene_dependencies QtQuick3D)
    target_link_libraries(ground-control PRIVATE Qt6::Quick3D)
    target_include_directories(ground-control PRIVATE ${AEROCOMMAND_SCENE_DIR})
endif()
target_compile_definitions(ground-control PRIVATE AEROCOMMAND_HAS_QUICK3D=${AEROCOMMAND_HAS_QUICK3D})
foreach(qml_file IN LISTS AEROCOMMAND_QML_FILES)
    get_filename_component(qml_name ${qml_file} NAME)
    set_source_files_properties(${qml_file} PROPERTIES QT_RESOURCE_ALIAS ${qml_name})
endforeach()
set_source_files_properties(${PROJECT_SOURCE_DIR}/ui/themes/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
set(AEROCOMMAND_QML_FILES ${AEROCOMMAND_QML_FILES} PARENT_SCOPE)
qt_add_qml_module(ground-control
    URI AeroCommand
    VERSION 1.0
    DEPENDENCIES QtPositioning QtLocation ${scene_dependencies}
    SOURCES telemetry_view_model.hpp telemetry_view_model.cpp
        navigation_view_model.hpp navigation_view_model.cpp
        mission_view_model.hpp mission_view_model.cpp
        mission_editor_view_model.hpp mission_editor_view_model.cpp
        mission_document_view_model.hpp mission_document_view_model.cpp
        ${scene_sources}
    QML_FILES ${AEROCOMMAND_QML_FILES})
target_link_libraries(ground-control PRIVATE Qt6::GuiPrivate AeroCommand::Application AeroCommand::Udp AeroCommand::LocalMissionFile Qt6::Quick Qt6::QuickControls2 Qt6::QuickDialogs2 Qt6::Location Qt6::Positioning)
aerocommand_configure_target(ground-control)
