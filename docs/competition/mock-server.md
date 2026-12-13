# Run the local mock server

## Start the server

Start the local Drogon server in one terminal. Leave it running while using the client.

```sh
. ./.env.client.example
./build/app/mock_server/mock_server --address 127.0.0.1 --port 8080 --test-token "$CLIENT_TOKEN"
```

The address and port above are the defaults. Port 0 selects an available port. Use Ctrl-C to stop the server. CMake uses an installed Drogon package or fetches Drogon on the first build. Running the server is offline.

## Play one loopback game

In a second terminal at the repository root, run the following against a mock using the example credentials. The example file supplies a dummy local token. The explicit URL keeps the game on loopback.

```sh
. ./.env.client.example
CLIENT_TOKEN="$CLIENT_TOKEN" ./build/app/train/train --url http://127.0.0.1:8080 --games 1 --player greedy
```

The public routes include `/health` and `/rules`. Game and match routes require bearer authentication. The mock plays a greedy opponent by default. `--opponent random` selects a random player. It exercises scheduling, legal moves and scoring. Use official match records to assess playing strength against Sova. [Mock game settings](mock-games.md) · [Saved competition evidence](../refactoring-baseline.md#saved-official-competition)

## Configure move deadlines

Mock turns allow 5000 ms plus 1000 ms of network grace. Override them with
`--move-limit-ms` and `--move-grace-ms`. The advertised deadline excludes grace.
Reading an expired game or submitting a late move records a timeout. The final
board preserves its stones, and the client receives zero stones for scoring.

To configure local deadlines, copy `.env.server.example` to `.env.server` in the directory
where you launch the server. Edit the numeric `KEY=value` entries and restart.
To select another file, run `./build/app/mock_server/mock_server --env-file path/to/server.env`.
cpp-dotenv loads the server file at startup. CLI flags override environment variables, which override the file. With no
overrides the competition defaults apply. Check the effective values at `GET /rules`.

## Test an interrupted submission

The mock can drop a reply after accepting a move. Run the loopback recovery fixture to exercise reconciliation and resume. [Fault settings](mock-faults.md) · [Recovery decisions](recovery.md)

```sh
ctest --test-dir build -R '^CompetitionCli\.FaultRecovery$' --output-on-failure
```

## Test a full match

Run the full 100-game match test against a local mock server with Node.js 22 and `ctest --test-dir build -R FullCompetitionMatch --output-on-failure`.

[Competition index](README.md) · [Documentation index](../README.md)
