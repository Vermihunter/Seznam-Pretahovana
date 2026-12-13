# Play a competition match

## Start a match

To play a competition match, set the client URL and token for the intended server in
`.env.client.local`. **Starting an official match consumes one attempt.** The client checks the quota
and saves the match ID before playing. Choose a fresh checkpoint filename for each match.

```sh
./build/app/compete/compete start --confirm-start --checkpoint match.json --player greedy --concurrency 4
```

## Paired openings and scoring

A full level-14 match has 50 opening pairs, 100 games in total. The client plays the same opening from opposite seats in each pair. The match score sums the client’s awarded stones across games. A completed loss still contributes the stones earned. A timeout earns zero, and games never issued before the match closes contribute zero. Wins and per-seat averages are reported separately. [Match scoring](../../src/mock_server/sessions/match_score.cpp) · [Paired schedule](../../src/mock_server/sessions/match_schedule.cpp)

## Quotas and closure

Use authenticated `GET /me` to see the account’s `matches` and `max_matches`. Training games use a separate allowance. The issue window determines when the server stops assigning new games. Previously issued games retain their own turn deadlines. [Training quotas](training-games.md) · [Mock match API](mock-games.md)

## Resume and read the score

To continue after an interruption, resume the saved ID against the same server:

```sh
./build/app/compete/compete resume "$(jq -er .match_id match.json)" --concurrency 4
```

Both commands print the server's score as JSON, including total stones and results by side.

[Competition index](README.md) · [Documentation index](../README.md)
