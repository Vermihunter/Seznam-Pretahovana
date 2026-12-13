add_executable(generate-dataset main.cpp)
target_link_libraries(generate-dataset PRIVATE dataset_cli_options)
