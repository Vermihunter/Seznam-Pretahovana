find_package(CURL 7.80 REQUIRED)

add_library(pretahovana_http STATIC game_log.cpp listings.cpp match_checkpoint.cpp remote_match.cpp game_scheduler.cpp move_recovery.cpp search_budget.cpp remote_game.cpp response.cpp transport.cpp match.cpp training.cpp client.cpp client_config.cpp)
target_compile_features(pretahovana_http PUBLIC cxx_std_23)
target_include_directories(pretahovana_http PUBLIC "${PROJECT_SOURCE_DIR}/include")
target_link_libraries(pretahovana_http PUBLIC pretahovana_core PRIVATE CURL::libcurl cpp_dotenv)
