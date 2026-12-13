set(cli_dir "${PROJECT_SOURCE_DIR}/src/cli/neural/nn-self-play")
add_executable(nn-self-play main.cpp "${cli_dir}/runner.cpp" "${PROJECT_SOURCE_DIR}/src/cli/offline/generate-dataset/options.cpp")
target_link_libraries(nn-self-play PRIVATE pretahovana_neural)
