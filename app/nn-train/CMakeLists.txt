add_executable(nn-train main.cpp options.cpp train.cpp checkpoint.cpp)
target_link_libraries(nn-train PRIVATE pretahovana_neural)
