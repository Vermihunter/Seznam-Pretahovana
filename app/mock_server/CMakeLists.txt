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

set(server_src "${PROJECT_SOURCE_DIR}/src/mock_server")
add_executable(mock_server
    main.cpp
    ${server_src}/middleware/move_fault_middleware.cpp
    ${server_src}/middleware/network_delay_middleware.cpp
    ${server_src}/server_config.cpp
    ${server_src}/server.cpp
    ${server_src}/controllers/health_controller.cpp
    ${server_src}/controllers/games_controller.cpp
    ${server_src}/controllers/account.cpp
    ${server_src}/controllers/matches_controller.cpp
    ${server_src}/controllers/rules_controller.cpp
    ${server_src}/middleware/bearer_auth.cpp
    ${server_src}/controllers/responses.cpp)
target_link_libraries(mock_server PRIVATE cpp_dotenv mock_server_sessions ${mock_http_library})
