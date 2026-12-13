add_library(pretahovana_tournament STATIC
    reporting/llm_report.cpp
    reporting/tournament_export.cpp)
target_link_libraries(pretahovana_tournament PUBLIC pretahovana_search nlohmann_json::nlohmann_json Threads::Threads)
