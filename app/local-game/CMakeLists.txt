set(cli_dir "${PROJECT_SOURCE_DIR}/src/cli/offline/local-game")
add_executable(local-game main.cpp "${cli_dir}/runner.cpp")
target_link_libraries(local-game PRIVATE pretahovana_tournament pretahovana_llm)
