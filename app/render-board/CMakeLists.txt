set(cli_dir "${PROJECT_SOURCE_DIR}/src/cli/offline/render-board")
add_executable(render-board main.cpp "${cli_dir}/runner.cpp")
target_link_libraries(render-board PRIVATE pretahovana_core)
