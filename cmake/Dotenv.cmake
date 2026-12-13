# cpp-dotenv bundles an ANTLR runtime whose minimum predates CMake 4.
function(add_project_dotenv)
    include(FetchContent)
    set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
    FetchContent_Declare(cpp_dotenv
        GIT_REPOSITORY https://github.com/adeharo9/cpp-dotenv.git
        GIT_TAG 8ed6f82dd5fdd437f6c2820b37ef88103b4e8360)
    FetchContent_MakeAvailable(cpp_dotenv)
endfunction()
