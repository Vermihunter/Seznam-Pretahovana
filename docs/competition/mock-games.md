# Exercise the mock game API

## Create a training game

Create a training game against the local opponent:

```sh
curl -s http://127.0.0.1:8080/games -H 'Authorization: Bearer local-test-token' -H 'Content-Type: application/json' -d '{"level":5,"side":"second"}'
```

Each mock server run allows 1,000 training games by default. Set `MOCK_MAX_GAMES` in `.env.server` or override it for one run with `--max-games N`. Match games do not consume it.

Use authenticated `GET /me` to see training results and move times grouped by level and side. The mock account is named `local`. Set its advertised match allowance with `MOCK_MAX_MATCHES` (default 1).

Training levels range from 1 to 13. Select the local opponent at server startup with `--opponent greedy` (default) or `--opponent random`. The chosen strategy applies at every training level.

## Request a match game

Create a level-14 competition match with an empty authenticated POST:

```sh
curl -s -X POST http://127.0.0.1:8080/matches -H 'Authorization: Bearer local-test-token'
```

Use the returned match ID in `POST /matches/{id}/next` to get a game and the current match state. Submit moves through `POST /games/{game_id}/moves`. If the server returns `wait_for_games`, finish a listed game and retry. A successful response with `game: null` means the match is complete.

## Handle closure and resume

Set `MOCK_MATCH_WINDOW_MS` in `.env.server` to configure the match issue window (default 6,000,000 ms, or 100 minutes). At `closes_at`, requests for new games return `409 match_closed`. Already-issued games keep their move deadlines, and unissued games contribute zero stones.

To resume a match, call authenticated `GET /matches/{id}`. Its `list` contains every issued game. For each entry with `status: "playing"`, use its `game` ID with `GET /games/{id}` to recover the current board.

[Competition index](README.md) · [Documentation index](../README.md)
