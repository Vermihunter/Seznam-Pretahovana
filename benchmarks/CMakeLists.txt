add_executable(search_benchmark search-throughput/search_benchmark.cpp)
target_link_libraries(search_benchmark PRIVATE pretahovana_search nlohmann_json::nlohmann_json)

# Embed frozen fixtures so benchmarks run from any working directory.
foreach(split IN ITEMS tuning held-out)
    string(REPLACE "-" "_" name "${split}")
    set(fixture "${CMAKE_CURRENT_SOURCE_DIR}/positions/v1/${split}.json")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${fixture}")
    file(READ "${fixture}" contents)
    file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/${name}_positions.hpp"
        CONTENT "constexpr char ${name}_positions[] = R\"fixture(${contents})fixture\";\n")
endforeach()
target_include_directories(search_benchmark PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")

add_executable(evaluation_ablation evaluation-ablation/evaluation_ablation.cpp)
target_link_libraries(evaluation_ablation PRIVATE pretahovana_tournament)
target_include_directories(evaluation_ablation PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")

add_executable(weight_tuning weight-tuning/weight_tuning.cpp)
target_link_libraries(weight_tuning PRIVATE pretahovana_tournament)
target_include_directories(weight_tuning PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")

add_executable(concurrent_search_benchmark concurrent-search/concurrent_search.cpp)
target_link_libraries(concurrent_search_benchmark PRIVATE pretahovana_tournament)
target_include_directories(concurrent_search_benchmark PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
target_compile_definitions(concurrent_search_benchmark PRIVATE BENCH_ARCHITECTURE="${CMAKE_SYSTEM_PROCESSOR}")

add_executable(symmetry_proof symmetry-proof/symmetry_proof.cpp)
target_link_libraries(symmetry_proof PRIVATE pretahovana_search nlohmann_json::nlohmann_json)

add_executable(cache_reuse_match cache-reuse/cache_reuse_match.cpp)
target_link_libraries(cache_reuse_match PRIVATE pretahovana_tournament)

add_executable(cache_reuse_replay cache-reuse/cache_reuse_replay.cpp)
target_link_libraries(cache_reuse_replay PRIVATE pretahovana_search nlohmann_json::nlohmann_json)

set(build_flags "${CMAKE_CXX_FLAGS}")
foreach(config IN ITEMS ${CMAKE_BUILD_TYPE} ${CMAKE_CONFIGURATION_TYPES})
    string(TOUPPER "${config}" upper)
    string(APPEND build_flags "$<$<CONFIG:${config}>: ${CMAKE_CXX_FLAGS_${upper}}>")
endforeach()
foreach(target IN ITEMS search_benchmark concurrent_search_benchmark symmetry_proof)
    target_compile_definitions(${target} PRIVATE
        BENCH_BUILD_TYPE="$<CONFIG>"
        BENCH_COMPILER="${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}"
        BENCH_CXX_FLAGS="${build_flags}")
endforeach()
