add_library(training_report STATIC remote/train/report.cpp)
target_link_libraries(training_report PUBLIC pretahovana_protocol)

add_library(dataset_cli_options STATIC offline/generate-dataset/options.cpp)
target_link_libraries(dataset_cli_options PUBLIC pretahovana_training)

if(PRETAHOVANA_ENABLE_NEURAL)
    add_library(neural_player_cli STATIC neural/neural_player_options.cpp)
    target_compile_definitions(neural_player_cli PUBLIC PRETAHOVANA_NEURAL_PLAYERS)
    target_link_libraries(neural_player_cli PUBLIC pretahovana_neural)
endif()

# Keep runner sources with their owning module and compile with each executable's options.
target_sources(compete PRIVATE remote/compete/runner.cpp remote/compete/options.cpp)
target_sources(generate-dataset PRIVATE offline/generate-dataset/runner.cpp)
target_sources(local-game PRIVATE offline/local-game/runner.cpp)
target_sources(mock_server PRIVATE remote/mock_server/runner.cpp)
target_sources(pretahovana PRIVATE offline/pretahovana/runner.cpp)
target_sources(render-board PRIVATE offline/render-board/runner.cpp)
target_sources(tournament PRIVATE offline/tournament/runner.cpp)
target_sources(train PRIVATE
    remote/train/runner.cpp
    remote/train/options.cpp
    remote/train/official_training.cpp)

if(PRETAHOVANA_ENABLE_NEURAL)
    target_sources(neural-compete PRIVATE remote/compete/runner.cpp remote/compete/options.cpp)
    target_sources(neural-check PRIVATE neural/neural-check/runner.cpp)
    target_sources(nn-benchmark PRIVATE neural/nn-benchmark/runner.cpp neural/nn-benchmark/options.cpp)
    target_sources(nn-evaluate PRIVATE neural/nn-evaluate/runner.cpp)
    target_sources(nn-reinforce PRIVATE
        neural/nn-reinforce/runner.cpp
        neural/nn-reinforce/settings.cpp
        neural/nn-reinforce/experiment.cpp)
    target_sources(nn-self-play PRIVATE neural/nn-self-play/runner.cpp)
    target_sources(nn-train PRIVATE
        neural/nn-train/runner.cpp
        neural/nn-train/options.cpp
        neural/nn-train/train.cpp
        neural/nn-train/checkpoint.cpp)
    target_sources(neural-tournament PRIVATE offline/tournament/runner.cpp)
    target_sources(neural-train PRIVATE
        remote/train/runner.cpp
        remote/train/options.cpp
        remote/train/official_training.cpp)
endif()
