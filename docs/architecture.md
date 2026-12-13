# Architecture

## Executable entry points

Each executable has its entry point and CMake target in `app/<name>/`. The runners
and argument handling live in `src/cli/` and `include/cli/`.

## Link a library

When adding a C++ consumer, link the target that owns the API. Use
`pretahovana_core` for rules and board geometry, `pretahovana_search` for
classical search and players, and `pretahovana_training` for offline datasets.
With the neural option enabled, `pretahovana_neural` provides inference and
model checkpoints. Link `pretahovana_neural_training` for supervised training,
candidate evaluation, or reinforcement learning.

## Find an implementation

| When working on | Start here |
| --- | --- |
| Rules, representation and legal moves | [Core engine](../include/core/) |
| Alpha-beta and Monte Carlo tree search | [Search implementations](../include/search/) |
| Evaluators and player selection | [Evaluation](../include/evaluation/) and [players](../include/players/) |
| Local games and paired results | [Tournament](../include/tournament/) |
| Game and match payloads | [Protocol](../include/protocol/) |
| Remote play and offline server fixtures | [HTTP client](../src/http/) and [mock server](../src/mock_server/) |
| Dataset generation, training and inference | [Training](../src/training/) and [neural](../src/neural/) |

[Documentation index](README.md)
