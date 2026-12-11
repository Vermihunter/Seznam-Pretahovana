add_executable(train main.cpp options.cpp report.cpp)
target_link_libraries(train PRIVATE pretahovana_http)

# Refresh Git metadata even when an incremental build has no source changes.
configure_file(clean-revision.sh clean-revision.sh COPYONLY)
set(revision_header "${CMAKE_CURRENT_BINARY_DIR}/build_revision.hpp")
add_custom_target(training_revision
    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${PROJECT_SOURCE_DIR}" "-DOUTPUT=${revision_header}" "-DCHECK_SCRIPT=${CMAKE_CURRENT_BINARY_DIR}/clean-revision.sh"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/build_revision.cmake"
    BYPRODUCTS "${revision_header}" VERBATIM)
add_dependencies(train training_revision)
target_sources(train PRIVATE official_training.cpp)
target_include_directories(train PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
find_package(CURL 7.80 REQUIRED)
target_link_libraries(train PRIVATE CURL::libcurl)
