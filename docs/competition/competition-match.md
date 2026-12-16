# Play a competition match

## Start a match

The Owl runner uses the same server settings and player roster as training. To play
one match with the frozen score player, run this from the repository root.
Starting consumes one competition attempt. On Linux with a systemd user manager,
use service mode for a real match. Pick a fresh checkpoint for each attempt.

```sh
./scripts/owl-server.py compete --env-file .env.client.official --player frozen \
  --checkpoint logs/competition/next-match.json --confirm-start --service
```

The command prints the service name and journal command, then returns. The
user service continues when the terminal closes. It restarts a crashed supervisor
and uses a two-minute watchdog if the supervisor itself stops responding.
The runner launches the selected roster entry's `compete` executable with its
player options and environment. Build the `compete` target in that entry's CMake
build directory first. The runner writes the final JSON score next to the checkpoint
with the suffix `.score.json`. Game logs use the suffix `.logs/` unless you
set `CLIENT_LOG_DIR`. The default checkpoint is `logs/competition/match.json`.
In service mode put client settings in the selected env file and player settings in
the roster so the service can load them again after a reboot.

After an interruption, use the same server, player and checkpoint. Resume also
works when the match allowance is exhausted.

```sh
./scripts/owl-server.py compete --env-file .env.client.official --player frozen \
  --checkpoint logs/competition/next-match.json --resume --service
```

For another match, pass a fresh `--checkpoint PATH` on start and use that same
path on resume. For a mock match, select the mock env file and URL as for training.

### Recovery during play

The supervisor resumes the saved match after a player crash. If the player stops
writing move records for 90 seconds, the supervisor terminates it and resumes
the same match. Use `--stall-seconds N` to change this threshold. Foreground
mode (omit `--service`) also restarts players. Service mode additionally
recovers when the supervisor process dies. A checkpoint lock prevents two
workers using the same checkpoint from submitting competing moves.

The runner records the server's existing match IDs on disk before starting the
client. If the server accepts the start and the client dies before publishing its
checkpoint, the runner looks for the staged ID or a single new server ID. If
the result is ambiguous, inspect the account's match list and restore the
verified ID to the checkpoint (`{"match_id":"..."}`). Keep the adjacent
`.attempt.json` and `.pending` evidence. Automatic recovery never repeats
the paid start.

The installed unit is enabled for subsequent user-manager startups. For
recovery before login after reboot, check `loginctl show-user "$USER" -p Linger`.
Enabling lingering with `loginctl enable-linger "$USER"` affects all enabled
user services. Recovery requires power, readable local files, network access and
time remaining on the server. Individual games can time out during an outage.
To intentionally stop supervision, use `systemctl --user stop UNIT`. To retire a
completed unit, use `systemctl --user disable --now UNIT`, substituting the name
printed at launch.

## Use the competition client directly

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
