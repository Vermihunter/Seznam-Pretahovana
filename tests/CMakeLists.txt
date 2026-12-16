include(FetchContent)
FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG 52eb8108c5bdec04579160ae17225d66034bd723 # v1.17.0
)
set(BUILD_GMOCK OFF CACHE BOOL "Build GoogleMock")
set(INSTALL_GTEST OFF CACHE BOOL "Install GoogleTest")
FetchContent_MakeAvailable(googletest)

add_executable(core_tests weight_tuning_score_test.cpp position_dataset_test.cpp exact_search_test.cpp phase_evaluator_test.cpp weighted_evaluator_test.cpp positional_evaluation_test.cpp connectivity_test.cpp move_history_test.cpp cached_search_test.cpp transposition_table_test.cpp position_key_test.cpp alpha_beta_player_test.cpp iterative_deepening_test.cpp alpha_beta_test.cpp negamax_test.cpp depth_limited_negamax_test.cpp material_evaluator_test.cpp evaluator_test.cpp protocol_position_test.cpp network_delay_test.cpp match_score_test.cpp match_issuance_test.cpp match_schedule_test.cpp match_session_store_test.cpp game_turn_test.cpp game_session_store_test.cpp protocol_json_test.cpp protocol_types_test.cpp game_test.cpp types_test.cpp coordinates_test.cpp neighbours_test.cpp geometry_test.cpp board_test.cpp captures_test.cpp move_execution_test.cpp reference_engine_test.cpp board_text_test.cpp board_render_test.cpp player_test.cpp random_player_test.cpp greedy_player_test.cpp opening_test.cpp local_game_test.cpp tournament_test.cpp tournament_export_test.cpp)
target_sources(core_tests PRIVATE mcts_options_test.cpp mcts_config_test.cpp mcts_node_test.cpp uct_score_test.cpp mcts_selection_test.cpp mcts_expansion_test.cpp rollout_test.cpp mcts_reward_test.cpp mcts_backpropagation_test.cpp mcts_iteration_test.cpp)
target_sources(core_tests PRIVATE score_proof_test.cpp)
target_sources(core_tests PRIVATE mcts_root_result_test.cpp mcts_search_test.cpp)
target_sources(core_tests PRIVATE mcts_player_test.cpp mcts_tree_test.cpp mcts_policies_test.cpp mcts_correctness_test.cpp)
target_sources(core_tests PRIVATE policy_value_predictor_test.cpp neural_policy_player_test.cpp neural_value_player_test.cpp neural_mcts_player_test.cpp dirichlet_root_noise_test.cpp neural_leaf_evaluator_test.cpp policy_move_order_test.cpp)
target_sources(core_tests PRIVATE training_sample_test.cpp training_dataset_test.cpp teacher_game_test.cpp temperature_sampling_test.cpp parallel_generation_test.cpp)
target_sources(core_tests PRIVATE symmetry_test.cpp dataset_split_test.cpp replay_buffer_test.cpp)
target_sources(core_tests PRIVATE llm_provider_test.cpp inference_budget_test.cpp rules_prompt_test.cpp board_state_prompt_test.cpp)
target_sources(core_tests PRIVATE move_response_schema_test.cpp move_response_validator_test.cpp move_fallback_test.cpp llm_player_test.cpp llm_telemetry_test.cpp)
target_link_libraries(core_tests PRIVATE GTest::gtest_main pretahovana_tournament pretahovana_training mock_server_sessions)

include(GoogleTest)
gtest_discover_tests(core_tests)

add_test(NAME GenerateDatasetCli.GeneratesAndResumesOffline
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/generate_dataset_test.sh $<TARGET_FILE:generate-dataset>)

add_test(NAME TournamentCli.OfflineMatch COMMAND tournament --player-a random --player-b greedy --games 4 --seed 42 --threads 2 --move-time-ms 1000)
add_test(NAME LlmCli.IndependentOfflinePlayers
    COMMAND node ${CMAKE_CURRENT_SOURCE_DIR}/llm_players_cli_test.mjs $<TARGET_FILE:local-game> $<TARGET_FILE:tournament> $<TARGET_FILE:compete>)
set_tests_properties(LlmCli.IndependentOfflinePlayers PROPERTIES TIMEOUT 30)
set_tests_properties(TournamentCli.OfflineMatch PROPERTIES PASS_REGULAR_EXPRESSION "\"game_count\":4")
add_test(NAME TournamentCli.RejectsOddGameCount COMMAND tournament --games 3)
set_tests_properties(TournamentCli.RejectsOddGameCount PROPERTIES WILL_FAIL TRUE)
target_compile_definitions(core_tests PRIVATE PROTOCOL_FIXTURES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/protocol")
set_property(SOURCE position_dataset_test.cpp APPEND PROPERTY COMPILE_DEFINITIONS POSITION_DATASET_DIR="${PROJECT_SOURCE_DIR}/benchmarks/positions/v1")

add_executable(provider_config_tests provider_config_test.cpp)
target_link_libraries(provider_config_tests PRIVATE GTest::gtest_main pretahovana_llm)
target_compile_definitions(provider_config_tests PRIVATE LLM_EXAMPLE_CONFIG="${PROJECT_SOURCE_DIR}/config/llm.example.json")
gtest_discover_tests(provider_config_tests)

add_executable(openai_provider_tests openai_provider_test.cpp)
target_link_libraries(openai_provider_tests PRIVATE GTest::gtest_main pretahovana_llm)
add_test(NAME OpenAIProvider.ResponsesApi COMMAND node ${CMAKE_CURRENT_SOURCE_DIR}/openai_fixture.mjs $<TARGET_FILE:openai_provider_tests>)
set_tests_properties(OpenAIProvider.ResponsesApi PROPERTIES TIMEOUT 20)

add_executable(ollama_provider_tests ollama_provider_test.cpp)
target_link_libraries(ollama_provider_tests PRIVATE GTest::gtest_main pretahovana_llm)
add_test(NAME OllamaProvider.ChatApi COMMAND node ${CMAKE_CURRENT_SOURCE_DIR}/ollama_fixture.mjs $<TARGET_FILE:ollama_provider_tests>)
set_tests_properties(OllamaProvider.ChatApi PROPERTIES TIMEOUT 20)

add_executable(http_transport_tests http_transport_test.cpp match_checkpoint_test.cpp remote_match_test.cpp game_scheduler_test.cpp move_recovery_test.cpp remote_game_test.cpp training_client_test.cpp match_client_test.cpp)
target_link_libraries(http_transport_tests PRIVATE GTest::gtest_main pretahovana_http)

add_test(NAME MockServer.LoopbackLifecycle
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/mock_server_test.sh $<TARGET_FILE:mock_server> $<TARGET_FILE:http_transport_tests> $<TARGET_FILE:train>)
set_tests_properties(MockServer.LoopbackLifecycle PROPERTIES TIMEOUT 15)

add_test(NAME MockServer.FullCompetitionMatch
    COMMAND node ${CMAKE_CURRENT_SOURCE_DIR}/full_match.mjs $<TARGET_FILE:mock_server>)
set_tests_properties(MockServer.FullCompetitionMatch PROPERTIES TIMEOUT 120)

add_test(NAME Http.PersistentConnections
    COMMAND node ${CMAKE_CURRENT_SOURCE_DIR}/http_connection_fixture.mjs $<TARGET_FILE:http_transport_tests>)
set_tests_properties(Http.PersistentConnections PROPERTIES TIMEOUT 10)

add_executable(http_response_tests http_response_test.cpp search_budget_test.cpp remote_player_options_test.cpp score_player_test.cpp win_proof_player_test.cpp)
target_sources(http_response_tests PRIVATE training_report_test.cpp)
target_link_libraries(http_response_tests PRIVATE GTest::gtest_main training_report pretahovana_http pretahovana_search)
target_compile_definitions(http_response_tests PRIVATE PROTOCOL_FIXTURES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/protocol")
gtest_discover_tests(http_response_tests)

add_test(NAME CompetitionCli.StartAndResume
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/compete_cli_test.sh $<TARGET_FILE:mock_server> $<TARGET_FILE:compete> $<TARGET_FILE:train>)
set_tests_properties(CompetitionCli.StartAndResume PROPERTIES TIMEOUT 60)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_test(NAME CompetitionCli.SupervisorRecovery
        COMMAND python3 ${CMAKE_CURRENT_SOURCE_DIR}/owl_competition_recovery.py
            $<TARGET_FILE:mock_server> $<TARGET_FILE:compete>)
    set_tests_properties(CompetitionCli.SupervisorRecovery PROPERTIES TIMEOUT 180)
endif()

add_test(NAME TrainingCli.SchedulesLevelsAndSeats
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/training_schedule_test.sh $<TARGET_FILE:mock_server> $<TARGET_FILE:train>)
set_tests_properties(TrainingCli.SchedulesLevelsAndSeats PROPERTIES TIMEOUT 30)

add_test(NAME CompetitionCli.FaultRecovery
    COMMAND node ${CMAKE_CURRENT_SOURCE_DIR}/competition_fault_recovery.mjs $<TARGET_FILE:mock_server> $<TARGET_FILE:compete>)
set_tests_properties(CompetitionCli.FaultRecovery PROPERTIES TIMEOUT 60)

add_test(NAME TournamentCli.AlphaBetaMatch COMMAND tournament --player-a alpha-beta --player-b greedy
    --max-depth 3 --node-limit 500 --endgame-empties 5 --games 4 --threads 2)
set_tests_properties(TournamentCli.AlphaBetaMatch PROPERTIES PASS_REGULAR_EXPRESSION "\"endgame_empties\":5.*\"game_count\":4")

add_test(NAME SearchBenchmark.ComparesEqualDepthResults
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/search_benchmark_test.sh $<TARGET_FILE:search_benchmark>)

add_test(NAME EvaluationAblation.PairedFeaturesAndHeldOutSelection
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/evaluation_ablation_test.sh $<TARGET_FILE:evaluation_ablation>)

add_test(NAME WeightTuning.SelectsOnTuningAndValidatesOneCandidate
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/weight_tuning_test.sh $<TARGET_FILE:weight_tuning>
        ${PROJECT_SOURCE_DIR}/benchmarks/weight-tuning/weight-grid.json
        ${PROJECT_SOURCE_DIR}/benchmarks/positions/v1)

add_test(NAME ConcurrentSearch.MeasuresPairedGamesAndDeadlines
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/concurrent_search_test.sh $<TARGET_FILE:concurrent_search_benchmark>)

add_test(NAME TrainingCli.CleanRevision
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/training_revision_test.sh ${PROJECT_SOURCE_DIR}/scripts/clean-revision.sh)

add_test(NAME MctsCli.LoadsConfigBeforeStartingGames
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/mcts_cli_test.sh $<TARGET_FILE:tournament> $<TARGET_FILE:train> $<TARGET_FILE:compete> $<TARGET_FILE:mock_server>)

if(TARGET neural-check)
    add_test(NAME Neural.ReinforceCli
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/nn_reinforce_test.sh $<TARGET_FILE:nn-reinforce>)
    add_test(NAME Neural.SelfPlayCli
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/neural_self_play_cli_test.sh $<TARGET_FILE:generate-dataset>
            $<TARGET_FILE:nn-train> $<TARGET_FILE:nn-self-play>)
    add_test(NAME Neural.PlayerCli
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/neural_players_cli_test.sh $<TARGET_FILE:neural-tournament>
            $<TARGET_FILE:neural-train> $<TARGET_FILE:neural-compete> $<TARGET_FILE:generate-dataset> $<TARGET_FILE:nn-train>)
    add_test(NAME Neural.TrainCli
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/nn_train_test.sh $<TARGET_FILE:generate-dataset> $<TARGET_FILE:nn-train> $<TARGET_FILE:nn-benchmark>)
    add_test(NAME Neural.BenchmarkCli
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/nn_benchmark_test.sh $<TARGET_FILE:nn-benchmark>)
    add_test(NAME Neural.LibtorchRuntime COMMAND neural-check)
    add_executable(neural_tests neural_device_test.cpp board_encoding_test.cpp legal_move_mask_test.cpp
        policy_value_network_test.cpp torch_policy_value_predictor_test.cpp model_checkpoint_test.cpp training_batch_test.cpp policy_value_loss_test.cpp supervised_training_test.cpp reinforcement_test.cpp candidate_tournament_test.cpp)
    target_link_libraries(neural_tests PRIVATE GTest::gtest_main pretahovana_neural_training)
    gtest_discover_tests(neural_tests)
endif()

add_test(NAME SymmetryProof.ClassifiesForcedMovesAndInterruptions
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/symmetry_proof_test.sh $<TARGET_FILE:symmetry_proof>)

add_executable(replay_tests replay_history_test.cpp catalog_test.cpp)
target_link_libraries(replay_tests PRIVATE GTest::gtest_main pretahovana_replay)
target_compile_definitions(replay_tests PRIVATE REPLAY_FIXTURES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/replay")
gtest_discover_tests(replay_tests)
