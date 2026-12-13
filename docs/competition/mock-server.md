# Run the local mock server

## Start the server

Start the local Drogon mock server and check it from another terminal:

```sh
./build/app/mock_server/mock_server --address 127.0.0.1 --port 8080
curl http://127.0.0.1:8080/health
```

The address and port above are the defaults. Port 0 selects an available port. Use Ctrl-C to stop the server. CMake uses an installed Drogon package or fetches Drogon on the first build. Running the server is offline.

## Authenticate requests

Protected mock routes expect `Authorization: Bearer local-test-token`. Choose a different dummy token with `--test-token TOKEN`. The mock uses local credentials only. The public paths are `/`, `/health`, `/rules`, and `/openapi.json`.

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

## Test a full match

Run the full 100-game match test against a local mock server with Node.js 22 and `ctest --test-dir build -R FullCompetitionMatch --output-on-failure`.

[Competition index](README.md) · [Documentation index](../README.md)
