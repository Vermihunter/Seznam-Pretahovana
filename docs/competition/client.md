# Configure the competition client

## Set the endpoint and token

The C++ HTTP client uses `CLIENT_BASE_URL` (an HTTP or HTTPS origin), `CLIENT_USER_AGENT`, and `CLIENT_TOKEN`. Requests select public or bearer-authenticated access and return redirects to the caller.

For the mock server, use the local values in [.env.client.example](../../.env.client.example). For official play, set the intended origin and supply its token through the environment or the ignored `.env.client.local` file. The C++ client reads that file from its working directory on first use. Exported variables take precedence. Keep real tokens out of commands, checkpoints and shared logs.

## Connection reuse

Each game worker owns one HTTP client and sends requests sequentially through its libcurl handle. Request options and headers are reset after each transfer. The connection cache survives, so a later request to the same origin can reuse a connection the server kept open. The default connection timeout is 2000 ms and the whole-request timeout is 5000 ms, configured with `CLIENT_CONNECT_TIMEOUT_MS` and `CLIENT_REQUEST_TIMEOUT_MS`. [Transport implementation](../../src/http/client/transport.cpp)

## Turn deadline

At receipt, the runner compares the server’s UTC deadline with the local wall clock, caps the remaining time at the advertised move limit, and subtracts `CLIENT_SUBMIT_RESERVE_MS` (default 2000 ms). It converts the result to a steady-clock search deadline. For example, with 4300 ms remaining on a 5000 ms turn, search gets up to 2300 ms from receipt. If the budget is exhausted the runner submits a legal fallback. [Budget calculation](../../src/http/competition/search_budget.cpp)

## Concurrent games

`CLIENT_CONCURRENCY` allows 1–20 workers, default 1. Each free worker requests a game through a serialized scheduler, then plays its turns independently. If the match server returns `wait_for_games`, issuance pauses until a local game finishes. Games already in flight can continue. [Scheduler](../../src/http/competition/game_scheduler.cpp)

## Uncertain submissions

A lost response can mean a move was accepted. The client checks the server position before deciding whether to retry. Match creation and restart use a saved match ID. [Move reconciliation and match recovery](recovery.md)

## Inspect game logs

The remote game runner appends to one JSON Lines file per game under `CLIENT_LOG_DIR`
(default `logs/`, relative to the working directory). For example:

```sh
jq -c 'select(.event == "move_chosen") | {ply, hole, nodes_visited, search_us}' logs/game-12.jsonl
```

Each resolved turn records submission latency in microseconds, including recovery time.
Failed attempts record the failure type and their own latency. The final record includes
the server's game status and stone counts. Resuming the same game appends to its file.

[Competition index](README.md) · [Documentation index](../README.md)
