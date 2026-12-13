set(cli_dir "${PROJECT_SOURCE_DIR}/src/cli/neural/nn-benchmark")
add_executable(nn-benchmark main.cpp "${cli_dir}/runner.cpp" "${cli_dir}/options.cpp")
target_link_libraries(nn-benchmark PRIVATE pretahovana_neural pretahovana_core)
target_compile_definitions(nn-benchmark PRIVATE
    BENCH_BUILD_TYPE="$<IF:$<BOOL:$<CONFIG>>,$<CONFIG>,unspecified>"
    BENCH_COMPILER="${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}")
