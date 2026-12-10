find_package(Drogon 1.9 CONFIG QUIET)
if(Drogon_FOUND)
    set(mock_http_library Drogon::Drogon)
else()
    include(FetchContent)
    set(BUILD_TESTING OFF)
    set(BUILD_CTL OFF)
    set(BUILD_EXAMPLES OFF)
    set(BUILD_ORM OFF)
    set(BUILD_YAML_CONFIG OFF)
    set(BUILD_BROTLI OFF)
    FetchContent_Declare(drogon
        GIT_REPOSITORY https://github.com/drogonframework/drogon.git
        GIT_TAG v1.9.11
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(drogon)
    set(mock_http_library drogon)
endif()

# cpp-dotenv bundles an ANTLR runtime whose minimum predates CMake 4.
function(add_server_dotenv)
    include(FetchContent)
    set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
    FetchContent_Declare(cpp_dotenv
        GIT_REPOSITORY https://github.com/adeharo9/cpp-dotenv.git
        GIT_TAG 8ed6f82dd5fdd437f6c2820b37ef88103b4e8360)
    FetchContent_MakeAvailable(cpp_dotenv)
endfunction()
add_server_dotenv()

set(server_src "${PROJECT_SOURCE_DIR}/src/mock_server")
add_executable(mock_server
    main.cpp
    ${server_src}/move_fault_middleware.cpp
    ${server_src}/network_delay_middleware.cpp
    ${server_src}/server_config.cpp
    ${server_src}/server.cpp
    ${server_src}/health_controller.cpp
    ${server_src}/games_controller.cpp
    ${server_src}/account.cpp
    ${server_src}/matches_controller.cpp
    ${server_src}/rules_controller.cpp
    ${server_src}/bearer_auth.cpp
    ${server_src}/responses.cpp)
target_link_libraries(mock_server PRIVATE cpp_dotenv mock_server_sessions ${mock_http_library})
