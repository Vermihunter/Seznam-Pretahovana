# Simulate network faults

## Add latency and jitter

To simulate network latency, set `MOCK_REQUEST_DELAY_MS` and `MOCK_RESPONSE_DELAY_MS` in the server environment. Each leg independently adds uniform jitter from zero to `MOCK_DELAY_JITTER_MS` and has a `MOCK_DELAY_SPIKE_PERCENT` chance of adding `MOCK_DELAY_SPIKE_MS`. All delays default to zero. Restart with the same `MOCK_DELAY_SEED` and request order to reproduce the sampled delays. These settings apply to routed requests after authentication.

## Inject failed moves

Set `MOCK_MOVE_FAULTS=unavailable,malformed,drop` to exercise three successive move requests. The first returns HTTP 503; the second sends invalid JSON. Both leave the board unchanged. The third applies a valid move and closes the connection before sending its response. After a dropped reply the client fetches the game. If the ply has advanced it continues from that snapshot. [Move reconciliation](recovery.md) Use `pass` for a normal request. The sequence runs once per server process and is empty by default.

[Competition index](README.md) · [Documentation index](../README.md)
