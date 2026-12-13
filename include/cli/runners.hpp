#pragma once

namespace pretahovana::apps {

int run_local_game(int argc, char** argv);
int run_neural_check(int argc, char** argv);
int run_generate_dataset(int argc, char** argv);
int run_pretahovana(int argc, char** argv);
int run_compete(int argc, char** argv);
int run_nn_train(int argc, char** argv);
int run_render_board(int argc, char** argv);
int run_train(int argc, char** argv);
int run_nn_reinforce(int argc, char** argv);
int run_mock_server(int argc, char** argv);
int run_nn_self_play(int argc, char** argv);
int run_nn_benchmark(int argc, char** argv);
int run_nn_evaluate(int argc, char** argv);
int run_tournament(int argc, char** argv);

} // namespace pretahovana::apps
