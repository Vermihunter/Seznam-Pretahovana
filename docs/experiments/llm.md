# LLM experiment evidence

## Can the player finish when a provider fails?

In the scripted mixed-response fixture, the player accepted 30 of 33 replies. The fallback handled one HTTP error, one malformed reply and one illegal move. In a separate zero-budget game, the fallback supplied all 17 moves for its seat without a provider request. These cases exercise recovery under deliberately injected failures. [CLI fixture and assertions](../../tests/llm_players_cli_test.mjs)

## How strong is a live model?

The repository has no published paired strength result for a live LLM against classical players. The proposed benchmark would hold openings and move budgets constant, swap seats, and record stones alongside the fraction of moves actually chosen by the model. That fraction matters because fallback moves also contribute to the final score. [Benchmark issue #247](https://github.com/Vermihunter/Seznam-Pretahovana/issues/247) · [Reading LLM telemetry](../algorithms/llm-report.md)
