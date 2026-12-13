find_package(CURL 7.80 REQUIRED)

add_library(pretahovana_http STATIC
    client/client.cpp
    client/client_config.cpp
    client/listings.cpp
    client/match.cpp
    client/response.cpp
    client/training.cpp
    client/transport.cpp
    competition/game_log.cpp
    competition/game_scheduler.cpp
    competition/match_checkpoint.cpp
    competition/move_recovery.cpp
    competition/remote_game.cpp
    competition/remote_match.cpp
    competition/search_budget.cpp)
target_compile_features(pretahovana_http PUBLIC cxx_std_23)
target_include_directories(pretahovana_http PUBLIC "${PROJECT_SOURCE_DIR}/include")
target_link_libraries(pretahovana_http PUBLIC pretahovana_core PRIVATE CURL::libcurl cpp_dotenv)
