add_executable(search_benchmark search_benchmark.cpp)
target_link_libraries(search_benchmark PRIVATE pretahovana_core)

# Embed the tuning fixtures so the benchmark can run from any working directory.
set(tuning_file "${CMAKE_CURRENT_SOURCE_DIR}/positions/v1/tuning.json")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${tuning_file}")
file(READ "${tuning_file}" tuning_json)
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/tuning_positions.hpp"
    CONTENT "constexpr char tuning_positions[] = R\"fixture(${tuning_json})fixture\";\n")
target_include_directories(search_benchmark PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")

set(build_flags "${CMAKE_CXX_FLAGS}")
foreach(config IN ITEMS ${CMAKE_BUILD_TYPE} ${CMAKE_CONFIGURATION_TYPES})
    string(TOUPPER "${config}" upper)
    string(APPEND build_flags "$<$<CONFIG:${config}>: ${CMAKE_CXX_FLAGS_${upper}}>")
endforeach()
target_compile_definitions(search_benchmark PRIVATE
    BENCH_BUILD_TYPE="$<CONFIG>"
    BENCH_COMPILER="${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}"
    BENCH_CXX_FLAGS="${build_flags}")
