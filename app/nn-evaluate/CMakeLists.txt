set(cli_dir "${PROJECT_SOURCE_DIR}/src/cli/neural/nn-evaluate")
add_executable(nn-evaluate main.cpp "${cli_dir}/runner.cpp")
target_link_libraries(nn-evaluate PRIVATE pretahovana_neural)
