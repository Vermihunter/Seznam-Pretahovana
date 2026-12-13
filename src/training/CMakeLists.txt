find_package(ZLIB 1.2.9 REQUIRED)
add_library(pretahovana_training STATIC
    dataset/dataset.cpp
    dataset/dataset_split.cpp
    reinforcement/replay_buffer.cpp
    self_play/parallel_generation.cpp)
target_link_libraries(pretahovana_training PUBLIC pretahovana_core PRIVATE ZLIB::ZLIB)
