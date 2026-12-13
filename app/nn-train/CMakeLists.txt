include(${PROJECT_SOURCE_DIR}/cmake/CLI11.cmake)

add_executable(nn-train main.cpp)
target_link_libraries(nn-train PRIVATE pretahovana_neural_training CLI11::CLI11)
