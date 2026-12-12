add_executable(nn-self-play main.cpp ../generate-dataset/options.cpp)
target_link_libraries(nn-self-play PRIVATE pretahovana_neural)
