find_package(Threads REQUIRED)
add_library(aerocommand_application STATIC simulator_demo.cpp live_telemetry.cpp mission_read_model.cpp mission_editor.cpp)
add_library(AeroCommand::Application ALIAS aerocommand_application)
target_link_libraries(aerocommand_application PUBLIC AeroCommand::Domain AeroCommand::Communication
    AeroCommand::Telemetry PRIVATE Threads::Threads)
target_include_directories(aerocommand_application PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
aerocommand_configure_target(aerocommand_application)
