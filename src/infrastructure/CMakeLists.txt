# Future adapters depend inward; application never links infrastructure.
add_library(aerocommand_infrastructure INTERFACE)
add_library(AeroCommand::Infrastructure ALIAS aerocommand_infrastructure)
target_link_libraries(aerocommand_infrastructure INTERFACE AeroCommand::Application)

find_package(nlohmann_json 3.11.3 EXACT CONFIG QUIET)
if(NOT nlohmann_json_FOUND)
    option(AEROCOMMAND_FETCH_DOCUMENT_DEPENDENCIES "Fetch pinned mission JSON dependency" ON)
    if(NOT AEROCOMMAND_FETCH_DOCUMENT_DEPENDENCIES)
        message(FATAL_ERROR "nlohmann_json 3.11.3 is required for mission documents")
    endif()
    include(FetchContent)
    FetchContent_Declare(nlohmann_json
        URL https://codeload.github.com/nlohmann/json/tar.gz/refs/tags/v3.11.3
        URL_HASH SHA256=0d8ef5af7f9794e3263480193c491549b2ba6cc74bb018906202ada498a79406
        TLS_VERIFY TRUE
        TIMEOUT 120 INACTIVITY_TIMEOUT 30 DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
    FetchContent_MakeAvailable(nlohmann_json)
endif()
add_library(aerocommand_mission_document STATIC mission_document.cpp)
add_library(AeroCommand::MissionDocument ALIAS aerocommand_mission_document)
target_include_directories(aerocommand_mission_document PUBLIC include)
target_link_libraries(aerocommand_mission_document PUBLIC AeroCommand::Domain PRIVATE nlohmann_json::nlohmann_json)
aerocommand_configure_target(aerocommand_mission_document)

if(AEROCOMMAND_BUILD_GROUND_CONTROL)
    find_package(Qt6 6.8 REQUIRED COMPONENTS Core)
    add_library(aerocommand_local_mission_file STATIC local_mission_file.cpp)
    add_library(AeroCommand::LocalMissionFile ALIAS aerocommand_local_mission_file)
    target_link_libraries(aerocommand_local_mission_file PUBLIC AeroCommand::MissionDocument Qt6::Core)
    aerocommand_configure_target(aerocommand_local_mission_file)
endif()
