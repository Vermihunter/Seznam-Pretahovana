cmake_minimum_required(VERSION 3.20)
project(Pretahovana LANGUAGES CXX)

set(CMAKE_CXX_EXTENSIONS OFF)
option(PRETAHOVANA_ENABLE_NEURAL "Build neural tools with LibTorch" OFF)

# cpp-dotenv bundles an ANTLR runtime whose minimum predates CMake 4.
function(add_project_dotenv)
    include(FetchContent)
    set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
    FetchContent_Declare(cpp_dotenv
        GIT_REPOSITORY https://github.com/adeharo9/cpp-dotenv.git
        GIT_TAG 8ed6f82dd5fdd437f6c2820b37ef88103b4e8360)
    FetchContent_MakeAvailable(cpp_dotenv)
endfunction()
add_project_dotenv()

add_subdirectory(src/core)
add_subdirectory(src/training)
add_subdirectory(src/http)
add_subdirectory(src/mock_server)
add_subdirectory(app/pretahovana)
add_subdirectory(app/render-board)
add_subdirectory(app/local-game)
add_subdirectory(app/tournament)
add_subdirectory(app/generate-dataset)
add_subdirectory(app/train)
add_subdirectory(app/compete)
add_subdirectory(app/mock_server)
add_subdirectory(benchmarks)

if(PRETAHOVANA_ENABLE_NEURAL)
    add_subdirectory(src/neural)
    add_subdirectory(app/neural-check)
    add_subdirectory(app/nn-benchmark)
    add_subdirectory(app/nn-train)
endif()

include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
