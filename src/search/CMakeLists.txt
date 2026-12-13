add_library(pretahovana_search STATIC
    alphabeta/score_player.cpp
    alphabeta/win_proof_player.cpp
    mcts/mcts_options.cpp
    mcts/mcts_config.cpp)
target_link_libraries(pretahovana_search PUBLIC pretahovana_core PRIVATE nlohmann_json::nlohmann_json)
set_property(SOURCE mcts/mcts_config.cpp APPEND PROPERTY COMPILE_DEFINITIONS
    MCTS_DEFAULT_CONFIG_FILE="${PROJECT_SOURCE_DIR}/config/mcts.json")
