find_package(ZLIB 1.2.9 REQUIRED)
add_library(pretahovana_training STATIC dataset.cpp dataset_split.cpp parallel_generation.cpp replay_buffer.cpp)
target_link_libraries(pretahovana_training PUBLIC pretahovana_core PRIVATE ZLIB::ZLIB)
