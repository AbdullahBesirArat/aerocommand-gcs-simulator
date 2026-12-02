add_executable(simulator main.cpp)
target_link_libraries(simulator PRIVATE AeroCommand::Application AeroCommand::Udp)
aerocommand_configure_target(simulator)
