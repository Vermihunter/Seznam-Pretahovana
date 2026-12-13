set(cli_dir "${PROJECT_SOURCE_DIR}/src/cli/offline/pretahovana")
add_executable(pretahovana main.cpp "${cli_dir}/runner.cpp")
target_link_libraries(pretahovana PRIVATE pretahovana_core)
