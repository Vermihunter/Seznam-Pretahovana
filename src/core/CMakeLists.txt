add_library(pretahovana_core STATIC game.cpp)
target_compile_features(pretahovana_core PUBLIC cxx_std_23)
target_include_directories(pretahovana_core PUBLIC "${PROJECT_SOURCE_DIR}/include")
