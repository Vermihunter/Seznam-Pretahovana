add_library(mock_server_sessions STATIC
    sessions/game_session_store.cpp
    sessions/game_state.cpp
    sessions/game_turn.cpp
    sessions/match_issuance.cpp
    sessions/match_schedule.cpp
    sessions/match_score.cpp
    sessions/match_session_store.cpp
    sessions/timestamp.cpp
    sessions/training_statistics.cpp)
target_link_libraries(mock_server_sessions PUBLIC pretahovana_protocol)

include("${PROJECT_SOURCE_DIR}/cmake/Drogon.cmake")
# Drogon discovers controllers through static registration in their object files.
add_library(pretahovana_mock_server OBJECT
    middleware/move_fault_middleware.cpp
    middleware/network_delay_middleware.cpp
    server_config.cpp
    server.cpp
    controllers/health_controller.cpp
    controllers/games_controller.cpp
    controllers/account.cpp
    controllers/matches_controller.cpp
    controllers/rules_controller.cpp
    middleware/bearer_auth.cpp
    controllers/responses.cpp)
target_link_libraries(pretahovana_mock_server PUBLIC mock_server_sessions ${mock_http_library} PRIVATE cpp_dotenv)
