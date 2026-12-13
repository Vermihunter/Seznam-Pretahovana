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
target_link_libraries(mock_server_sessions PUBLIC pretahovana_core)
