add_executable(train main.cpp options.cpp report.cpp)
target_link_libraries(train PRIVATE pretahovana_http)
