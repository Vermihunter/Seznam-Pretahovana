# Architecture

## Follow a turn

A local tournament supplies a board, the side to move and search limits to `IPlayer::choose_move`. The player selects a hole. The runner checks the result and applies the move through the core board API. Remote play uses the same player interface and submits the hole to the server. [Player interface](../include/players/player.hpp) · [Local games](engine/README.md) · [Competition client](competition/client.md)

## Dependency direction

Each arrow points from a library to a project library it links. The diagram shows the classical engine and client paths. The target table also covers optional neural tools, the mock server and CLI support. [CMake target table](development/library-targets.md)

```mermaid
flowchart LR
    tournament --> search --> core
    training --> search
    llm --> http --> protocol --> core
```

## Where a change belongs

| Responsibility | Module |
| --- | --- |
| Number holes, find legal placements, flip stones and score a position | [Core](../include/core/) |
| Explore continuations with alpha-beta or Monte Carlo tree search | [Search](../include/search/) |
| Score a position at a search leaf | [Evaluation](../include/evaluation/) |
| Turn a board and limits into a move using a particular strategy | [Players](../include/players/) |
| Alternate players, enforce local turn budgets and aggregate paired results | [Tournament](../include/tournament/) |
| Decode wire positions and game or match payloads | [Protocol](../src/protocol/) |
| Send requests, schedule games and recover interrupted submissions | [HTTP](../src/http/) |
| Serve local API fixtures and maintain game and match sessions | [Mock server](../src/mock_server/) |
| Load policy/value checkpoints and run inference | [Neural](../src/neural/) |
| Generate datasets, train candidates and evaluate promotion | [Training](../src/training/) |
| Build prompts and obtain moves from configured model providers | [LLM](../include/llm/) |
| Parse flags and connect a command to its libraries | [Executable targets](../app/) · [CLI runners](../src/cli/) |

## Choose a library boundary

Evaluation policies and classical player templates can share the search target. Giving each header directory its own library would add link choices for consumers without isolating another compiled dependency. Neural inference has a different boundary: consumers that load a model need LibTorch, while classical search and dataset generation build independently. [Search target](../src/search/CMakeLists.txt) · [Neural target](../src/neural/CMakeLists.txt)
