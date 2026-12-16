cmake_minimum_required(VERSION 3.20)
project(Pretahovana LANGUAGES CXX)

set(CMAKE_CXX_EXTENSIONS OFF)
option(PRETAHOVANA_ENABLE_NEURAL "Build neural tools with LibTorch" OFF)
option(PRETAHOVANA_ENABLE_REPLAY_VIEWER "Build the gtkmm replay viewer" OFF)

set(PRETAHOVANA_SANITIZER "" CACHE STRING "Project instrumentation: address,undefined or thread")
set_property(CACHE PRETAHOVANA_SANITIZER PROPERTY STRINGS "" "address,undefined" "thread")
if(NOT PRETAHOVANA_SANITIZER STREQUAL "" AND NOT PRETAHOVANA_SANITIZER MATCHES "^(address,undefined|thread)$")
    message(FATAL_ERROR "Unsupported PRETAHOVANA_SANITIZER: ${PRETAHOVANA_SANITIZER}")
endif()

include(cmake/Dotenv.cmake)
add_project_dotenv()

include(cmake/Json.cmake)
find_package(Threads REQUIRED)

add_subdirectory(src/core)
add_subdirectory(src/search)
add_subdirectory(src/protocol)
add_subdirectory(src/replay)
add_subdirectory(src/tournament)
if(PRETAHOVANA_ENABLE_NEURAL)
    add_subdirectory(src/neural)
endif()
add_subdirectory(src/training)
add_subdirectory(src/http)
add_subdirectory(src/llm)
add_subdirectory(src/mock_server)
add_subdirectory(app/pretahovana)
add_subdirectory(app/render-board)
if(PRETAHOVANA_ENABLE_REPLAY_VIEWER)
    enable_language(C)
    add_subdirectory(app/replay-viewer)
endif()
add_subdirectory(app/local-game)
add_subdirectory(app/tournament)
add_subdirectory(app/generate-dataset)
add_subdirectory(app/train)
add_subdirectory(app/compete)
add_subdirectory(app/mock_server)
add_subdirectory(benchmarks)

if(PRETAHOVANA_ENABLE_NEURAL)
    add_subdirectory(app/neural-check)
    add_subdirectory(app/nn-benchmark)
    add_subdirectory(app/nn-train)
    add_subdirectory(app/nn-self-play)
    add_subdirectory(app/nn-evaluate)
    add_subdirectory(app/nn-reinforce)
endif()

add_subdirectory(src/cli)

include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

include(cmake/ProjectDiagnostics.cmake)

# Apply diagnostics privately to targets declared in our source directories.
if(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang|AppleClang)$" AND NOT MSVC)
    get_property(subdirs DIRECTORY PROPERTY SUBDIRECTORIES)
    foreach(subdir IN LISTS subdirs)
        file(RELATIVE_PATH relative_dir "${CMAKE_CURRENT_SOURCE_DIR}" "${subdir}")
        if(relative_dir MATCHES "^(src/|app/|benchmarks$|tests$)")
            get_property(targets DIRECTORY "${subdir}" PROPERTY BUILDSYSTEM_TARGETS)
            foreach(target IN LISTS targets)
                get_target_property(kind "${target}" TYPE)
                if(kind MATCHES "^(EXECUTABLE|STATIC_LIBRARY|SHARED_LIBRARY|OBJECT_LIBRARY)$")
                    apply_project_diagnostics("${target}" "${kind}")
                endif()
            endforeach()
        endif()
    endforeach()
elseif(PRETAHOVANA_SANITIZER)
    message(FATAL_ERROR "Sanitizer presets require a GNU-style GCC or Clang toolchain")
endif()

find_package(Doxygen QUIET)
if(Doxygen_FOUND)
    # Share the root settings and keep the generated site in the active build tree.
    file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/Doxyfile.project" CONTENT
"@INCLUDE = \"${CMAKE_CURRENT_SOURCE_DIR}/Doxyfile\"
OUTPUT_DIRECTORY = \"${CMAKE_CURRENT_BINARY_DIR}/api\"
")
    add_custom_target(docs
        COMMAND Doxygen::doxygen "${CMAKE_CURRENT_BINARY_DIR}/Doxyfile.project"
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
        COMMENT "Generating searchable API documentation"
        VERBATIM)
endif()
