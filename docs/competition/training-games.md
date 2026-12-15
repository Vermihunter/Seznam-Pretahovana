# Play remote training games

## Run a training session

Train against the running mock server with the URL and token from `.env.client.local`:

```sh
./build/app/train/train --level 3 --side random --player greedy --games 10 --concurrency 2
```

## Read the run report

The command prints JSON for the current run. It includes game, win, loss and timeout counts,
mean awarded stones (a timeout earns zero), and average move submission latency in milliseconds.
The `levels` array breaks down the same figures by level and actual seat. Latency runs from
submission until the turn is resolved, including retries. It excludes move selection and is
`null` when there were no submissions.

## Defaults and quota

The defaults are one game
at level 1, a random side, the greedy player, and concurrency from the client configuration.
Before starting, it reads the training quota from `/me`. If fewer than `--games` remain,
it reports the requested and available counts and exits before creating a game.
Use `--url` to override `CLIENT_BASE_URL`. Set `CLIENT_TOKEN` in the environment or client file.

## Identify an official training run

Official training on `pretahovana.prcek.io` requires a clean Git checkout and a
`train` binary built from its current commit. After committing, run
`cmake --build build --target train`. Before the quota check, the client verifies
the revision. It groups official game logs under
`CLIENT_LOG_DIR/YYYYMMDDTHHMMSSZ_<short-sha>/` (default root `logs/`), using the
UTC commit time. Each game's opening record includes the full SHA, player, level and seat.

## Play every level

To exercise the benchmark schedule against the local mock, run:

```sh
./build/app/train/train --url http://127.0.0.1:8080 --level all --games 26 --player alpha-beta-vulnerability
```

`--games` is the total budget. With `--level all`, the client visits levels 1–13
in order and alternates seats each game. After 26 games it has played each level
once from each seat. Larger budgets repeat the cycle, and smaller budgets stop
at the requested count. Use `--side` with a single level.

[Competition index](README.md) · [Documentation index](../README.md)

## Benchmark a roster of players

Run these commands from the server-tools checkout. Select the connection profile
with `--env-file`, before or after either subcommand.

```sh
./scripts/owl-server.py me --env-file ~/Projects/Seznam-Pretahovana/.env.client.local
./scripts/owl-server.py me --env-file ~/Projects/Seznam-Pretahovana/.env.client.official
./scripts/owl-server.py train --env-file ~/Projects/Seznam-Pretahovana/.env.client.official --level 13 --games 20 --players frozen owl-response
```

A profile uses single-line `CLIENT_*=value` settings such as the ones in
`.env.client.example`. Set `CLIENT_BASE_URL` to the server and `CLIENT_TOKEN`
to its token. Quotes, comments and optional `export` prefixes are supported.
File values are literal. The selected file supplies the credentials even when
another token is exported. An explicit `--url` overrides the file URL. The URL
defaults to the official server if omitted. Other client settings such as
timeouts are passed to the training executable. Without `--env-file`, the
command uses the existing shell settings and official token-file fallback.

The example spends 40 training games. Each player finishes 10 first-seat games
and 10 second-seat games before the next player starts. For odd counts, first
gets the extra game. Use `--side second` to spend every game on that seat.
The server chooses the opening independently for each game.

Edit `config/owl-players.json`, or supply `--config PATH`. Each named entry
sets the working directory relative to the config file, the training executable
relative to that directory, the client’s player selector, and optional search
flags. An optional `env` object sets per-player environment variables such as the opening book path. Omit `--players` to run the full roster in config order. The `frozen` entry runs this checkout’s Release build of `alpha-beta-score`. The two experimental entries refer to separate worktrees. On a fresh clone, use `--players frozen` or configure paths to your other player builds.

Each invocation gets its own directory under `logs/owl-runs`; use `--out DIR`
to change the parent. `summary.json` contains quota snapshots, wins, losses,
timeouts, awarded stones and seat reports. Each batch contains the client’s raw
report, stderr, per-game search logs, and the full `GET /games/{id}` responses
with move histories. A stopped run retains its completed batches. Starting
another run requests new games.
