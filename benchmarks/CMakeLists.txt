add_executable(search_benchmark search_benchmark.cpp)
target_link_libraries(search_benchmark PRIVATE pretahovana_core)

set(build_flags "${CMAKE_CXX_FLAGS}")
foreach(config IN ITEMS ${CMAKE_BUILD_TYPE} ${CMAKE_CONFIGURATION_TYPES})
    string(TOUPPER "${config}" upper)
    string(APPEND build_flags "$<$<CONFIG:${config}>: ${CMAKE_CXX_FLAGS_${upper}}>")
endforeach()
target_compile_definitions(search_benchmark PRIVATE
    BENCH_BUILD_TYPE="$<CONFIG>"
    BENCH_COMPILER="${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}"
    BENCH_CXX_FLAGS="${build_flags}")
