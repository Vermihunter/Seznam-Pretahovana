find_package(Torch 2.14.1 EXACT CONFIG REQUIRED)
find_package(ZLIB 1.2.9 REQUIRED)
add_library(pretahovana_neural STATIC
    inference/device.cpp
    inference/legal_move_mask.cpp
    model/model_checkpoint.cpp
    model/policy_value_network.cpp)
target_link_libraries(pretahovana_neural PUBLIC pretahovana_search ${TORCH_LIBRARIES} PRIVATE ZLIB::ZLIB)
