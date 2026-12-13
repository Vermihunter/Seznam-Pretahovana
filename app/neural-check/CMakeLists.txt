set(cli_dir "${PROJECT_SOURCE_DIR}/src/cli/neural/neural-check")
add_executable(neural-check main.cpp "${cli_dir}/runner.cpp")
target_link_libraries(neural-check PRIVATE pretahovana_neural)
