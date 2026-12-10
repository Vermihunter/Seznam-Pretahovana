cmake_minimum_required(VERSION 3.20)
project(Pretahovana LANGUAGES CXX)

set(CMAKE_CXX_EXTENSIONS OFF)

add_subdirectory(src/core)
add_subdirectory(src/http)
add_subdirectory(src/mock_server)
add_subdirectory(app/pretahovana)
add_subdirectory(app/render-board)
add_subdirectory(app/local-game)
add_subdirectory(app/tournament)
add_subdirectory(app/mock_server)

include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
