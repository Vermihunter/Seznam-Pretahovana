# Přetahovaná

A C++23 project for Přetahovaná, a two-player game on a 37-hole hexagonal board. Run without arguments to print the game’s name, or pass a hole number to inspect its coordinates and neighbours.

The competition client transport requires libcurl 7.80 or later. On Ubuntu, install `libcurl4-openssl-dev` before configuring CMake.

Build and run from the project root:

```sh
cmake -S . -B build
cmake --build build
./build/app/pretahovana/pretahovana
./build/app/pretahovana/pretahovana 18
```

The [pre-refactoring baseline](docs/refactoring-baseline.md) records saved competition
evidence and reproducible build, test and Release benchmark measurements (M8.1).

Each executable has its entry point and CMake target in `app/<name>/`. The runners
and argument handling live in `src/cli/` and `include/cli/`.

When adding a C++ consumer, link the target that owns the API. Use
`pretahovana_core` for rules and board geometry, `pretahovana_search` for
classical search and players, and `pretahovana_training` for offline datasets.
With the neural option enabled, `pretahovana_neural` provides inference and
model checkpoints. Link `pretahovana_neural_training` for supervised training,
candidate evaluation, or reinforcement learning.

## Optional neural build

The default build uses only the classical engine. For neural tools on Linux x86-64,
extract the pinned LibTorch 2.14.1 shared distribution outside the repository.
Use the [CPU archive](https://download.pytorch.org/libtorch/cpu/libtorch-shared-with-deps-2.14.1%2Bcpu.zip)
or the [CUDA 13.0 archive](https://download.pytorch.org/libtorch/cu130/libtorch-shared-with-deps-2.14.1%2Bcu130.zip).
Both use the C++11 libstdc++ ABI. Build with a compatible compiler and keep its
default `_GLIBCXX_USE_CXX11_ABI=1`. For CUDA, install the matching toolkit
and a compatible NVIDIA driver.

```sh
cmake -S . -B build-neural -DPRETAHOVANA_ENABLE_NEURAL=ON -DBUILD_TESTING=ON \
  -DCMAKE_PREFIX_PATH=/absolute/path/to/libtorch
cmake --build build-neural --target neural-check neural_tests nn-benchmark nn-train nn-reinforce generate-dataset neural-tournament neural-train neural-compete
ctest --test-dir build-neural -R '^Neural' --output-on-failure
./build-neural/app/neural-check/neural-check --device auto
```

`neural-check` creates a tensor and prints its device. By default, `auto`
uses CUDA when available and falls back to CPU. Use `--device cpu` to force CPU
or `--device cuda` to require a visible CUDA device. The check works offline.

Use `save_model_checkpoint(path, *network, model_id)` to publish a checkpoint after
a training update. Choose a new model ID when weights change. The versioned file
contains the hex board size, feature encoding, network dimensions, and named float32 weights.
`load_model_checkpoint(path, expected_holes)` checks the file and restores the
network on CPU, including checkpoints saved from CUDA. Pass the restored network
and model ID to the predictor along with the desired inference device.

Benchmark the model's forward pass offline:

```sh
./build-neural/app/nn-benchmark/nn-benchmark --device cpu --batch-size 32 --warmup 10 --repetitions 100 --seed 42
```

Add `--model FILE` to measure a saved checkpoint. Without it, the benchmark uses
the default network initialized with the seed. Each timed forward pass uses the same
seeded batch of synthetic board features already on the device. JSON reports batch
latency in milliseconds and throughput in positions per second. CUDA timings wait
for the device to finish each batch. Model loading, input preparation, and warmup
are outside the measurement.

## Offline training datasets

Generate offline MCTS self-play games with the classical build. The dataset tools require zlib 1.2.9 or later (Ubuntu package `zlib1g-dev`).

```sh
cmake -S . -B build
cmake --build build --target generate-dataset --parallel
./build/app/generate-dataset/generate-dataset --output build/teacher-demo --games 4 --threads 2 --seed 42 --simulations 64
```

Four completed games produce 132 training samples. The command writes a manifest and one checksummed binary shard per game. Progress goes to stderr and the final JSON summary goes to stdout. Rerun the same command to resume. For alpha-beta self-play, use a fresh output directory and replace `--simulations 64` with `--teacher alphabeta --max-depth 2`. Run with `--help` for all options. [Dataset format and API](docs/training-dataset.md)

Train a policy/value model on those games with the optional neural build. For this
four-game example, reserve one of the four opening groups for validation.

```sh
./build-neural/app/nn-train/nn-train --dataset build/teacher-demo --output build/teacher-model \
  --validation-percent 25 --epochs 3 --device cpu
./build-neural/app/nn-train/nn-train --output build/teacher-model --resume --epochs 5 --device cpu
```

`build/teacher-model/best.pt` contains the weights from the epoch with the lowest
validation loss. `training.pt` records the latest completed epoch, AdamW state,
settings and dataset split. Keep the source datasets at their original paths to
resume. The second command trains two more epochs. To start a new run from the
best weights, pass `--warm-start build/teacher-model/best.pt` with a dataset and
a new output directory.

`nn-reinforce` runs offline self-play, trains a candidate, and evaluates it against the champion. [Start or resume a reinforcement experiment](docs/training-dataset.md#running-an-offline-reinforcement-experiment)

A neural build can use the trained policy directly through the player interface.
Load the checkpoint once, then call the same player on each turn.

```cpp
#include <players/neural/neural_policy_player.hpp>
#include <neural/inference/device.hpp>
#include <neural/inference/torch_policy_value_predictor.hpp>

using namespace pretahovana;
NeuralPolicyPlayer<> player(neural::load_policy_value_predictor<>(
    "build/teacher-model/best.pt", neural::select_device("auto")));
auto result = player.choose_move(board, side_to_move, limits);
```

Use `NeuralValuePlayer<>` from `<players/neural/neural_value_player.hpp>` with the same
checkpoint loader to look one move ahead. It evaluates legal successor boards
in a batch and chooses the move with the lowest predicted value for the opponent.
The final placement uses the exact stone margin.

For deeper search, pass a `NeuralLeafEvaluator<>` holding the loaded predictor to
`AlphaBetaPlayer<CompetitionGeometry, NeuralLeafEvaluator<>>`. At the depth limit,
the network sees the side to move. A prediction of +0.5 on the 37-hole board
scores +19 stones. Terminal boards use the actual margin. Each move search owns
its transposition table, so cached scores only apply to that search and checkpoint.

Alpha-beta accepts an optional ordering predictor as its third constructor argument.
It searches the legal cached move first, then the previous principal variation's
move, then the remaining legal holes by decreasing policy probability. Ties use
the lower hole index. Zero-probability moves remain eligible. If inference
fails or the legal probabilities are invalid, search uses classical ordering.

```cpp
std::shared_ptr<const PolicyValuePredictor<>> model =
    neural::load_policy_value_predictor<>("build/teacher-model/best.pt", neural::select_device("cpu"));
AlphaBetaPlayer<> ordered({}, MaterialEvaluator<>{}, model);
AlphaBetaPlayer<CompetitionGeometry, NeuralLeafEvaluator<>> both({}, NeuralLeafEvaluator<>(model), model);
```

Omit the third argument to use classical ordering with either evaluator.

For neural MCTS, pass the same predictor and your MCTS options to
`NeuralMctsPlayer<>` from `<players/neural/neural_mcts_player.hpp>`. PUCT uses the policy
priors from the first move selection. Each new nonterminal leaf supplies its
value and priors in one prediction. The player retains these predictions with
the game tree and clears them when `set_predictor` switches model IDs. The
configured endgame threshold still switches the root to the exact solver.

The optional build provides `neural-tournament`, `neural-train`, and `neural-compete`.
They accept the same game and search options as their classical counterparts, plus
`neural-policy`, `neural-value`, `neural-alphabeta`, and `neural-mcts` as player names.
Pass a frozen checkpoint with `--model`. The two tournament seats share that checkpoint.
`--device` accepts `cpu`, `cuda`, or `auto` (default). For example, run an offline pair:

```sh
./build-neural/app/tournament/neural-tournament --model build/teacher-model/best.pt --device cpu \
  --player-a neural-mcts --player-b alpha-beta --games 2 --seed 7000 --move-time-ms 100
```

Neural alpha-beta uses the value head for leaf evaluation. Add `--policy-ordering on` to
also order moves with the policy head (default off). Use `--mcts-config FILE` to set the
PUCT exploration constant, simulation cap, and root endgame threshold for neural MCTS.
The tournament JSON includes the model ID, resolved device, per-seat scores, and move timings.
[Paired neural-player benchmark](benchmarks/neural-players.md)

## LLM provider configuration

Copy [config/llm.example.json](config/llm.example.json) to `config/llm.json` and set `model` to an installed Ollama model.
The provider library loads the file with `load_provider_config(path)`. Both `provider` and `model` are required.

| Provider | Default endpoint | Reasoning options |
| --- | --- | --- |
| `ollama` | `http://127.0.0.1:11434` | Boolean `think` or `reasoning_effort` of `low`, `medium`, or `high` |
| `openai` | `https://api.openai.com` | `reasoning_effort` supported by the selected model |

Both providers accept an optional `endpoint` origin, positive integer `max_output_tokens`,
`temperature`, and `top_p`. Omit generation options to use the model's defaults.
For paid OpenAI inference, select `openai` explicitly and supply `OPENAI_API_KEY` through the environment.
The game client continues to use its own `CLIENT_TOKEN`.

With Ollama running, play one game as first against Greedy, or play a tournament pair
from both sides of the same opening:

```sh
./build/app/local-game/local-game --player-a llm --llm-a-config config/llm.json --llm-a-budget-ms 2000
./build/app/tournament/tournament --player-a llm --llm-a-config config/llm.json --player-b greedy --games 2
```

Each seat has its own settings. For example, add `--player-b llm --llm-b-config config/opponent.json`
to select a second model. The `--llm-a-provider`, `--llm-a-model`, and `--llm-a-endpoint` flags
can supply the settings directly or override a file. Use the same flags with `--llm-b-` for B.
The per-seat inference cap defaults to 5000 ms. Zero uses the local fallback on every turn.
`tournament --move-time-ms` still limits the whole turn for both players.
These player options are available for offline games and tournaments. Check with the organizers
before using an external inference service in an official match.

To use the player from C++, link `pretahovana_llm` and construct one provider per player.
This example gives inference up to two seconds per turn. A shorter search deadline takes precedence.
Queueing, prompt construction, transfer and decoding share the deadline. The remote game
client sets aside submission time when it calculates the search deadline.

```cpp
#include <config/provider_config.hpp>
#include <llm/llm_player.hpp>

using namespace pretahovana::llm;
const auto config = load_provider_config("config/llm.json");
LLMPlayer<> player(make_provider(config), config.model, std::chrono::seconds{2});
```

Each request contains the rules, the current position from the moving side's perspective,
and the legal holes. The player prepares a greedy fallback locally before calling the
provider. After `choose_move`, `last_decision()` reports who chose the move and why a
fallback was used. A full board skips inference.

After a local game, the terminal shows how many moves each LLM chose and how often the
fallback played. Add `--output qwen-game.json` to save the same JSON report as a tournament.
To inspect player A's totals and the moves where a fallback played, run

```sh
jq '.statistics.a.llm' qwen-game.json
jq '.games[].moves[] | select(.llm.source == "fallback") | {hole, reason: .llm.fallback_reason}' qwen-game.json
```

`.config.a.llm` records the provider, model, prompt version, budget and generation settings.
`model_move_fraction` is the share of played moves the model chose. A request that misses
the game deadline still counts toward latency and token usage. Each request records elapsed
client time, available provider timings and token counts. Errors are recorded by category.

To estimate cost, add `pricing` to the provider config with `input_usd_per_million` and
`output_usd_per_million` set to your rates. Set both to zero for free inference.
`estimated_cost_usd` is `null` when pricing is absent or a billable token count is unknown.

## Running games

Run the full 100-game match test against a local mock server with Node.js 22 and `ctest --test-dir build -R FullCompetitionMatch --output-on-failure`.

Train against the running mock server with the URL and token from `.env.client.local`:

```sh
./build/app/train/train --level 3 --side random --player greedy --games 10 --concurrency 2
```

The command prints JSON for the current run. It includes game, win, loss and timeout counts,
mean awarded stones (a timeout earns zero), and average move submission latency in milliseconds.
The `levels` array breaks down the same figures by level and actual seat. Latency runs from
submission until the turn is resolved, including retries. It excludes move selection and is
`null` when there were no submissions. The defaults are one game
at level 1, a random side, the greedy player, and concurrency from the client configuration.
Before starting, it reads the training quota from `/me`. If fewer than `--games` remain,
it reports the requested and available counts and exits before creating a game.
Use `--url` to override `CLIENT_BASE_URL`. Set `CLIENT_TOKEN` in the environment or client file.

Official training on `pretahovana.prcek.io` requires a clean Git checkout and a
`train` binary built from its current commit. After committing, run
`cmake --build build --target train`. Before the quota check, the client verifies
the revision. It groups official game logs under
`CLIENT_LOG_DIR/YYYYMMDDTHHMMSSZ_<short-sha>/` (default root `logs/`), using the
UTC commit time. Each game's opening record includes the full SHA, player, level and seat.

To exercise the benchmark schedule against the local mock, run:

```sh
./build/app/train/train --url http://127.0.0.1:8080 --level all --games 26 --player alpha-beta-vulnerability
```

`--games` is the total budget. With `--level all`, the client visits levels 1–13
in order and alternates seats each game. After 26 games it has played each level
once from each seat. Larger budgets repeat the cycle, and smaller budgets stop
at the requested count. Use `--side` with a single level.

To play a competition match, set the client URL and token for the intended server in
`.env.client.local`. Starting a match consumes one attempt. The client checks the quota
and saves the match ID before playing. Choose a fresh checkpoint filename for each match.

```sh
./build/app/compete/compete start --confirm-start --checkpoint match.json --player greedy --concurrency 4
```

To continue after an interruption, resume the saved ID against the same server:

```sh
./build/app/compete/compete resume "$(jq -er .match_id match.json)" --concurrency 4
```

Both commands print the server's score as JSON, including total stones and results by side.

Render a 37-cell board string as a hexagon:

```sh
./build/app/render-board/render-board 'x....x.....oo....oo...........x...o..'
```

Play a reproducible local game with RandomPlayer first and GreedyPlayer second, then display the final board and stone counts:

```sh
./build/app/local-game/local-game
```

Local games are untimed by default. Pass a per-move budget as the fifth argument to `run_game` to give each turn a fresh deadline. Players must check their deadline and return cooperatively. The runner waits for `choose_move` to return, so a player that never returns will stall the game. A late move ends the game before it changes the board or history. Use `awarded_stones(side)` for the result: the late player receives zero stones and the opponent keeps their current count.

Run an offline tournament from the project root and save the JSON report:

```sh
./build/app/tournament/tournament --player-a random --player-b greedy --games 10 --seed 42 --threads 2 --output results.json
```

The classical MCTS configuration lives in [config/mcts.json](config/mcts.json).
Edit the UCT exploration constant, per-move simulation cap, seed, or rollout strategy
there. Select `--player mcts` in train or compete, or `--player-a mcts` /
`--player-b mcts` in tournament. All three commands accept `--mcts-config FILE`
to load a different configuration. After a move and its reply, MCTS keeps the subtree
that matches both stone colors and the side to move. Each turn gets a fresh simulation
budget and uses the configured seed. Starting a new game clears the tree.
Use `--node-limit N` to cap stored nodes per player, including the root and retained
descendants. A full tree selects by completed visits, with the lowest legal hole as
the fallback when no child has a visit.
The default `"rollout": "uniform_random"` samples all legal moves during simulation.
Set `"rollout": "capture_gain"` to prefer the move that immediately flips the most
opponent stones. Ties are sampled uniformly, including positions where no move captures.

Set `"endgame_empties": 6` in the MCTS config to switch to alpha-beta when six or fewer
holes remain at the start of a turn. Zero (the default) disables the switch. The solver
uses the same move deadline and node limit. If time or nodes run out, it plays the
best move from its deepest completed search, or the lowest legal hole if none finished.
On solver turns, `mcts.endgame` reports nodes visited, completed depth and the exact
stone margin divided by board size from the mover's perspective. This `exact_reward`
is null until the search reaches the end of the game.

In C++, `MctsPlayer::set_policies` accepts optional callbacks for child selection,
action priors indexed by hole, and nonterminal leaf values. The leaf callback receives
an owned board and side to move. It returns a finite value in `[-1, 1]` for that side,
or `std::nullopt` to cancel the iteration. Terminal leaves use the terminal reward.
Replacing policies clears the tree. After a search, `root_visit_distribution()` gives
the normalized cumulative child visits, including visits retained from earlier turns.

```sh
./build/app/tournament/tournament --player-a mcts --player-b greedy --games 2
```

Each MCTS move in a tournament report or a remote `move_chosen` log entry has an
`mcts` object. It records completed simulations, allocated tree nodes, maximum tree
depth in plies from the current position, and root visits by hole index. An occupied
hole has `null` visits. Root visit counts in the report cover the current search.
Move selection also uses visits retained from earlier turns. `reused_nodes` counts
the retained nodes included in `tree_nodes`. An interrupted
expansion counts toward tree size and depth. Move timing is in `thinking_ns` for tournaments
and `search_us` for remote logs.

Select `alpha-beta` in the tournament, training or competition client to play
iterative-deepening search with material evaluation. It searches up to four plies
by default. Use `--max-depth N` to set the usual depth and `--node-limit N` to cap work per move.
With `--endgame-empties 6`, the player attempts to solve the game once six or fewer
holes remain, even if this exceeds the usual depth. If the time or node budget
runs out, it uses the deepest completed search, or a legal fallback if none finished.
The default threshold of zero disables the extension.
The tournament's `--move-time-ms` sets the per-move deadline; the remote clients
use the server deadline and their configured submission reserve.
The training and competition clients also accept `--player alpha-beta-vulnerability`,
which uses the same search with material and vulnerability both weighted at 1.
To try retaining the 1 MiB search table between turns, select
`--player alpha-beta-vulnerability-reuse`. Each game starts with an empty table.

```sh
./build/app/tournament/tournament --player-a alpha-beta --player-b greedy --max-depth 4 --games 10 --seed 42
```

Games come in pairs with swapped sides. Omit `--output` to print JSON to standard output. Add `--move-time-ms 100` for a 100 ms budget per move.

To try strategic weights in a local C++ tournament, pass a `WeightedEvaluator`
to the alpha-beta player. This example gives an extra point for each permanent
friendly stone and each vulnerable enemy stone, relative to the opponent.

```cpp
#include <players/classical/alpha_beta_player.hpp>
#include <tournament/tournament.hpp>
#include <evaluation/weighted_evaluator.hpp>

using namespace pretahovana;
const WeightedEvaluator<> evaluator({.permanent = 1, .vulnerability = 1});
AlphaBetaPlayer<CompetitionGeometry, WeightedEvaluator<>> strategic({.max_depth = 4}, evaluator);
AlphaBetaPlayer<> material({.max_depth = 4});
auto games = run_paired_tournament(strategic, material, 100, 42);
```

`evaluator.breakdown(board, side)` gives each feature's signed contribution.
The search clamps their sum to the possible stone margin. A finished board
always uses the actual margin.

Use `PhaseEvaluator` from `<evaluation/phase_evaluator.hpp>` to supply separate opening,
midgame, and endgame weights. The evaluator selects weights for each position
searched. Opening lasts while more than two thirds of the holes are empty,
midgame while more than one third are empty, and endgame covers the rest.
On the 37-hole board the transitions occur at 24 and 12 empty holes.

```cpp
const EvaluationWeights baseline{.vulnerability = 1};
auto endgame = baseline;
endgame.permanent = 1;
const PhaseEvaluator<> phased(baseline, baseline, endgame);
AlphaBetaPlayer<CompetitionGeometry, PhaseEvaluator<>> player({.max_depth = 4}, phased);
```

To benchmark search speed, build and run the standalone Release target:

```sh
cmake -S . -B build/bench-release -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build/bench-release --target search_benchmark
./build/bench-release/benchmarks/search_benchmark > build/bench-release/search.json
```

The benchmark compares a disabled transposition table with a 1 MiB table on
the first five games of the [versioned position dataset](benchmarks/positions/README.md), covering
opening, midgame, and six-empty-hole positions from seeds 42–46. Both searches
must finish depth six within two million nodes and agree on the move and score.
The JSON records the positions, build settings, nodes per second, completed
depth, cutoffs, and wall time. Compare timings from the same machine and build.

To compare strategic features by final stones, build `evaluation_ablation` in
the same Release directory. The [evaluation experiment](benchmarks/evaluation-ablation.md)
includes the commands and paired-game results.
To tune combinations against the vulnerability baseline, run the
[weight search](benchmarks/weight-tuning.md).
Compare search latency and scoring at 1–8 workers with the
[concurrent search benchmark](benchmarks/concurrent-search.md).
Compare MCTS configurations against the frozen vulnerability player with the
[paired MCTS benchmark](benchmarks/mcts-tuning.md).

Start the local Drogon mock server and check it from another terminal:

```sh
./build/app/mock_server/mock_server --address 127.0.0.1 --port 8080
curl http://127.0.0.1:8080/health
```

The address and port above are the defaults. Port 0 selects an available port. Use Ctrl-C to stop the server. CMake uses an installed Drogon package or fetches Drogon on the first build. Running the server is offline.

Protected mock routes expect `Authorization: Bearer local-test-token`. Choose a different dummy token with `--test-token TOKEN`. The mock uses local credentials only. The public paths are `/`, `/health`, `/rules`, and `/openapi.json`.

Create a training game against the local opponent:

```sh
curl -s http://127.0.0.1:8080/games -H 'Authorization: Bearer local-test-token' -H 'Content-Type: application/json' -d '{"level":5,"side":"second"}'
```

Each mock server run allows 1,000 training games by default. Set `MOCK_MAX_GAMES` in `.env.server` or override it for one run with `--max-games N`. Match games do not consume it.

Use authenticated `GET /me` to see training results and move times grouped by level and side. The mock account is named `local`. Set its advertised match allowance with `MOCK_MAX_MATCHES` (default 1).

Create a level-14 competition match with an empty authenticated POST:

```sh
curl -s -X POST http://127.0.0.1:8080/matches -H 'Authorization: Bearer local-test-token'
```

Use the returned match ID in `POST /matches/{id}/next` to get a game and the current match state. Submit moves through `POST /games/{game_id}/moves`. If the server returns `wait_for_games`, finish a listed game and retry. A successful response with `game: null` means the match is complete.

Set `MOCK_MATCH_WINDOW_MS` in `.env.server` to configure the match issue window (default 6,000,000 ms, or 100 minutes). At `closes_at`, requests for new games return `409 match_closed`. Already-issued games keep their move deadlines, and unissued games contribute zero stones.

To simulate network latency, set `MOCK_REQUEST_DELAY_MS` and `MOCK_RESPONSE_DELAY_MS` in the server environment. Each leg independently adds uniform jitter from zero to `MOCK_DELAY_JITTER_MS` and has a `MOCK_DELAY_SPIKE_PERCENT` chance of adding `MOCK_DELAY_SPIKE_MS`. All delays default to zero. Restart with the same `MOCK_DELAY_SEED` and request order to reproduce the sampled delays. These settings apply to routed requests after authentication.

Set `MOCK_MOVE_FAULTS=unavailable,malformed,drop` to exercise three successive move requests. The first returns HTTP 503; the second sends invalid JSON. Both leave the board unchanged. The third applies a valid move and closes the connection before sending its response. Retry with the original ply to recover the current game. Use `pass` for a normal request. The sequence runs once per server process and is empty by default.

To resume a match, call authenticated `GET /matches/{id}`. Its `list` contains every issued game. For each entry with `status: "playing"`, use its `game` ID with `GET /games/{id}` to recover the current board.

The `alpha-beta-proof` player uses material and vulnerability alpha-beta. With 18 or fewer empty holes it saves a fallback, then searches for a forced win within the same move deadline. A completed proof is recorded as `forced_win` in the turn log. Use a Release build with CPU-native optimizations for timed local or server runs.

```bash
./build/app/train/train --url https://pretahovana.prcek.io --player alpha-beta-proof --max-depth 37 --level 13 --side second --games 1 --concurrency 1
```

Training levels range from 1 to 13. Select the local opponent at server startup with `--opponent greedy` (default) or `--opponent random`. The chosen strategy applies at every training level.

Mock turns allow 5000 ms plus 1000 ms of network grace. Override them with
`--move-limit-ms` and `--move-grace-ms`. The advertised deadline excludes grace.
Reading an expired game or submitting a late move records a timeout. The final
board preserves its stones, and the client receives zero stones for scoring.

To configure local deadlines, copy `.env.server.example` to `.env.server` in the directory
where you launch the server. Edit the numeric `KEY=value` entries and restart.
To select another file, run `./build/app/mock_server/mock_server --env-file path/to/server.env`.
cpp-dotenv loads the server file at startup. CLI flags override environment variables, which override the file. With no
overrides the competition defaults apply. Check the effective values at `GET /rules`.

The C++ client reads `.env.client.local` from its working directory on first use. Set `CLIENT_CONNECT_TIMEOUT_MS` for connection setup and `CLIENT_REQUEST_TIMEOUT_MS` for the whole request. Use positive integers in milliseconds. Exported variables take precedence over the file. The defaults are 2000 ms and 5000 ms respectively.

The remote game runner reserves `CLIENT_SUBMIT_RESERVE_MS` (default 2000 ms) for submitting the move. If no search time remains, it immediately submits the first legal move.

Set `CLIENT_CONCURRENCY` to the number of remote games to play at once (1–20, default 1). Each worker requests its next game when free.

The remote game runner appends to one JSON Lines file per game under `CLIENT_LOG_DIR`
(default `logs/`, relative to the working directory). For example:

```sh
jq -c 'select(.event == "move_chosen") | {ply, hole, nodes_visited, search_us}' logs/game-12.jsonl
```

Each resolved turn records submission latency in microseconds, including recovery time.
Failed attempts record the failure type and their own latency. The final record includes
the server's game status and stone counts. Resuming the same game appends to its file.

The C++ HTTP client uses `CLIENT_BASE_URL` (an HTTP or HTTPS origin), `CLIENT_USER_AGENT`, and `CLIENT_TOKEN`. Requests select public or bearer-authenticated access and return redirects to the caller.

For a local HTTP client such as curl, copy `.env.client.example` to
`.env.client.local` and load it in the client shell:

```sh
. ./.env.client.local
curl -s "$CLIENT_BASE_URL/games" -H "Authorization: Bearer $CLIENT_TOKEN" -H "Content-Type: application/json" -d '{"level":1}'
```

Set `CLIENT_TOKEN` to the server's local test token. Both local env files are
ignored by Git.
