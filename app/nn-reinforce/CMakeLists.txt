set(cli_dir "${PROJECT_SOURCE_DIR}/src/cli/neural/nn-reinforce")
add_executable(nn-reinforce main.cpp "${cli_dir}/runner.cpp" "${cli_dir}/settings.cpp" "${cli_dir}/experiment.cpp")
target_link_libraries(nn-reinforce PRIVATE pretahovana_neural)
target_compile_definitions(nn-reinforce PRIVATE REINFORCE_DEFAULTS="${PROJECT_SOURCE_DIR}/config/reinforcement.json")
