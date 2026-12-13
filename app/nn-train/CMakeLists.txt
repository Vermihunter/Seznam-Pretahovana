set(cli_dir "${PROJECT_SOURCE_DIR}/src/cli/neural/nn-train")
add_executable(nn-train main.cpp "${cli_dir}/runner.cpp" "${cli_dir}/options.cpp" "${cli_dir}/train.cpp" "${cli_dir}/checkpoint.cpp")
target_link_libraries(nn-train PRIVATE pretahovana_neural)
