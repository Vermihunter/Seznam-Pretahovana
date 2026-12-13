# Refresh Git metadata even when an incremental build has no source changes.
configure_file("${PROJECT_SOURCE_DIR}/scripts/clean-revision.sh" clean-revision.sh COPYONLY)
set(revision_header "${CMAKE_CURRENT_BINARY_DIR}/build_revision.hpp")
add_custom_target(training_revision
    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${PROJECT_SOURCE_DIR}" "-DOUTPUT=${revision_header}" "-DCHECK_SCRIPT=${CMAKE_CURRENT_BINARY_DIR}/clean-revision.sh"
            -P "${PROJECT_SOURCE_DIR}/cmake/build_revision.cmake"
    BYPRODUCTS "${revision_header}" VERBATIM)

function(use_training_revision target)
    add_dependencies(${target} training_revision)
    target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
endfunction()
