find_package(Torch 2.14.1 EXACT CONFIG REQUIRED)
find_package(ZLIB 1.2.9 REQUIRED)

add_library(pretahovana_neural STATIC device.cpp legal_move_mask.cpp policy_value_network.cpp model_checkpoint.cpp training_batch.cpp policy_value_loss.cpp supervised_training.cpp reinforcement.cpp)
target_include_directories(pretahovana_neural PUBLIC "${PROJECT_SOURCE_DIR}/include")
target_compile_features(pretahovana_neural PUBLIC cxx_std_23)
target_link_libraries(pretahovana_neural PUBLIC ${TORCH_LIBRARIES} pretahovana_training)
target_link_libraries(pretahovana_neural PRIVATE ZLIB::ZLIB)
