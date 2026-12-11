find_package(Torch 2.14.1 EXACT CONFIG REQUIRED)

add_library(pretahovana_neural INTERFACE)
target_compile_features(pretahovana_neural INTERFACE cxx_std_23)
target_link_libraries(pretahovana_neural INTERFACE ${TORCH_LIBRARIES})
