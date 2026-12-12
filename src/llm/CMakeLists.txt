add_library(pretahovana_llm STATIC ollama_provider.cpp openai_provider.cpp model_config.cpp ../config/provider_config.cpp)
target_link_libraries(pretahovana_llm PUBLIC pretahovana_http)
