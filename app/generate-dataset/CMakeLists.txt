set(cli_dir "${PROJECT_SOURCE_DIR}/src/cli/offline/generate-dataset")
add_executable(generate-dataset main.cpp "${cli_dir}/runner.cpp" "${cli_dir}/options.cpp")
target_link_libraries(generate-dataset PRIVATE pretahovana_training)
