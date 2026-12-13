add_library(pretahovana_protocol STATIC
    position.cpp
    json/error.cpp
    json/game.cpp
    json/listings.cpp
    json/match.cpp
    json/move.cpp
    json/training.cpp)
target_link_libraries(pretahovana_protocol PUBLIC pretahovana_core nlohmann_json::nlohmann_json)
