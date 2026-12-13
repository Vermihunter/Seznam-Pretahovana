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
