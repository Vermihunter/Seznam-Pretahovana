add_executable(nn-benchmark main.cpp)
target_link_libraries(nn-benchmark PRIVATE pretahovana_neural nlohmann_json::nlohmann_json)
target_compile_definitions(nn-benchmark PRIVATE
    BENCH_BUILD_TYPE="$<IF:$<BOOL:$<CONFIG>>,$<CONFIG>,unspecified>"
    BENCH_COMPILER="${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}")
