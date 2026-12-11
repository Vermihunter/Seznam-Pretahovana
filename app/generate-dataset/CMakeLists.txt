add_executable(generate-dataset main.cpp options.cpp)
target_link_libraries(generate-dataset PRIVATE pretahovana_training)
