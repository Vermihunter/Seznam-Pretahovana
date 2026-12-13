# Read LLM game statistics

## Inspect per-seat and per-move results

After a local game, the terminal shows how many moves each LLM chose and how often the
fallback played. Add `--output qwen-game.json` to save the same JSON report as a tournament.
To inspect player A's totals and the moves where a fallback played, run

```sh
jq '.statistics.a.llm' qwen-game.json
jq '.games[].moves[] | select(.llm.source == "fallback") | {hole, reason: .llm.fallback_reason}' qwen-game.json
```

`.config.a.llm` records the provider, model, prompt version, budget and generation settings.
`model_move_fraction` is the share of played moves the model chose. A request that misses
the game deadline still counts toward latency and token usage. Each request records elapsed
client time, available provider timings and token counts. Errors are recorded by category.

## Estimate inference cost

To estimate cost, add `pricing` to the provider config with `input_usd_per_million` and
`output_usd_per_million` set to your rates. Set both to zero for free inference.
`estimated_cost_usd` is `null` when pricing is absent or a billable token count is unknown.

[Algorithms index](README.md) · [Documentation index](../README.md)
