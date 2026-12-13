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
