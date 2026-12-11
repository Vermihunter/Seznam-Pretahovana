# Refresh Git metadata even when an incremental build has no source changes.
configure_file(clean-revision.sh clean-revision.sh COPYONLY)
set(revision_header "${CMAKE_CURRENT_BINARY_DIR}/build_revision.hpp")
add_custom_target(training_revision
    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${PROJECT_SOURCE_DIR}" "-DOUTPUT=${revision_header}" "-DCHECK_SCRIPT=${CMAKE_CURRENT_BINARY_DIR}/clean-revision.sh"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/build_revision.cmake"
    BYPRODUCTS "${revision_header}" VERBATIM)
find_package(CURL 7.80 REQUIRED)

function(add_training_client target)
    add_executable(${target} main.cpp options.cpp report.cpp official_training.cpp)
    add_dependencies(${target} training_revision)
    target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
    target_link_libraries(${target} PRIVATE pretahovana_http CURL::libcurl ${ARGN})
endfunction()
add_training_client(train)
if(PRETAHOVANA_ENABLE_NEURAL)
    add_training_client(neural-train neural_player_cli)
endif()
