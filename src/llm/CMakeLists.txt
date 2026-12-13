add_library(pretahovana_llm STATIC
    providers/ollama_provider.cpp
    providers/openai_provider.cpp
    model_config.cpp
    providers/provider_config.cpp)
target_link_libraries(pretahovana_llm PUBLIC pretahovana_http)
