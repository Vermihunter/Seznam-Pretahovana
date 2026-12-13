# Configure the competition client

## Set the endpoint and token

The C++ HTTP client uses `CLIENT_BASE_URL` (an HTTP or HTTPS origin), `CLIENT_USER_AGENT`, and `CLIENT_TOKEN`. Requests select public or bearer-authenticated access and return redirects to the caller.

For a local HTTP client such as curl, copy `.env.client.example` to
`.env.client.local` and load it in the client shell:

```sh
. ./.env.client.local
curl -s "$CLIENT_BASE_URL/games" -H "Authorization: Bearer $CLIENT_TOKEN" -H "Content-Type: application/json" -d '{"level":1}'
```

Set `CLIENT_TOKEN` to the server's local test token. Both local env files are
ignored by Git.

## Set timeouts and concurrency

The C++ client reads `.env.client.local` from its working directory on first use. Set `CLIENT_CONNECT_TIMEOUT_MS` for connection setup and `CLIENT_REQUEST_TIMEOUT_MS` for the whole request. Use positive integers in milliseconds. Exported variables take precedence over the file. The defaults are 2000 ms and 5000 ms respectively.

The remote game runner reserves `CLIENT_SUBMIT_RESERVE_MS` (default 2000 ms) for submitting the move. If no search time remains, it immediately submits the first legal move.

Set `CLIENT_CONCURRENCY` to the number of remote games to play at once (1–20, default 1). Each worker requests its next game when free.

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
