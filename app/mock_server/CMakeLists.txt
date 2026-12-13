set(cli_dir "${PROJECT_SOURCE_DIR}/src/cli/remote/mock_server")
add_executable(mock_server main.cpp "${cli_dir}/runner.cpp")
target_link_libraries(mock_server PRIVATE pretahovana_mock_server)
