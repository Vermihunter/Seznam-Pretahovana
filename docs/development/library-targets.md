# CMake library targets

## Engine and applications

The right column lists direct project-library dependencies. CMake also supplies third-party dependencies such as libcurl for HTTP and Drogon for the mock server.

| Target | Links to |
| --- | --- |
| `pretahovana_core` | None |
| `pretahovana_search` | `pretahovana_core` |
| `pretahovana_tournament` | `pretahovana_search` |
| `pretahovana_protocol` | `pretahovana_core` |
| `pretahovana_http` | `pretahovana_protocol` |
| `pretahovana_llm` | `pretahovana_http` |
| `mock_server_sessions` | `pretahovana_protocol` |
| `pretahovana_mock_server` | `mock_server_sessions` |
| `pretahovana_training` | `pretahovana_search` |

## Optional neural build

| Target | Links to |
| --- | --- |
| `pretahovana_neural` | `pretahovana_search` |
| `pretahovana_neural_training` | `pretahovana_training`, `pretahovana_neural`, and privately `pretahovana_tournament` |

## CLI support

Each executable has an entry point in `app/<name>/`. CMake attaches its runner from `src/cli/` and links the libraries that command uses. Three support targets handle code reused by commands or tests. [Runner definitions](../../src/cli/CMakeLists.txt)

| Target | Links to |
| --- | --- |
| `training_report` | `pretahovana_protocol` |
| `dataset_cli_options` | `pretahovana_training` |
| `neural_player_cli` (neural build) | `pretahovana_neural` |

[Architecture](../architecture.md) · [Build and test](../build.md)
