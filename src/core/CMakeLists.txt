find_package(Threads REQUIRED)
add_library(pretahovana_core STATIC game.cpp mcts_options.cpp ../config/mcts_config.cpp ../protocol/position.cpp)
target_sources(pretahovana_core PRIVATE llm_report.cpp win_proof_player.cpp score_player.cpp)
set_property(SOURCE ../config/mcts_config.cpp APPEND PROPERTY COMPILE_DEFINITIONS
    MCTS_DEFAULT_CONFIG_FILE="${PROJECT_SOURCE_DIR}/config/mcts.json")
target_compile_features(pretahovana_core PUBLIC cxx_std_23)
target_include_directories(pretahovana_core PUBLIC "${PROJECT_SOURCE_DIR}/include")
target_link_libraries(pretahovana_core PUBLIC Threads::Threads)

find_package(nlohmann_json 3 CONFIG QUIET)
if(NOT nlohmann_json_FOUND)
    include(FetchContent)
    FetchContent_Declare(nlohmann_json
        GIT_REPOSITORY https://github.com/nlohmann/json.git
        GIT_TAG v3.11.3
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(nlohmann_json)
endif()
target_link_libraries(pretahovana_core PUBLIC nlohmann_json::nlohmann_json)
