add_executable(nn-reinforce main.cpp settings.cpp experiment.cpp)
target_link_libraries(nn-reinforce PRIVATE pretahovana_neural)
target_compile_definitions(nn-reinforce PRIVATE REINFORCE_DEFAULTS="${PROJECT_SOURCE_DIR}/config/reinforcement.json")
