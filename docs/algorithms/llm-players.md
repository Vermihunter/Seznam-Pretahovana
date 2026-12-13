# Configure an LLM player

## Select a provider and model

Copy [config/llm.example.json](../../config/llm.example.json) to `config/llm.json` and set `model` to an installed Ollama model.
The provider library loads the file with `load_provider_config(path)`. Both `provider` and `model` are required.

| Provider | Default endpoint | Reasoning options |
| --- | --- | --- |
| `ollama` | `http://127.0.0.1:11434` | Boolean `think` or `reasoning_effort` of `low`, `medium`, or `high` |
| `openai` | `https://api.openai.com` | `reasoning_effort` supported by the selected model |

Both providers accept an optional `endpoint` origin, positive integer `max_output_tokens`,
`temperature`, and `top_p`. Omit generation options to use the model's defaults.
For paid OpenAI inference, select `openai` explicitly and supply `OPENAI_API_KEY` through the environment.
The game client continues to use its own `CLIENT_TOKEN`.

## Configure each seat

With Ollama running, play one game as first against Greedy, or play a tournament pair
from both sides of the same opening:

```sh
./build/app/local-game/local-game --player-a llm --llm-a-config config/llm.json --llm-a-budget-ms 2000
./build/app/tournament/tournament --player-a llm --llm-a-config config/llm.json --player-b greedy --games 2
```

Each seat has its own settings. For example, add `--player-b llm --llm-b-config config/opponent.json`
to select a second model. The `--llm-a-provider`, `--llm-a-model`, and `--llm-a-endpoint` flags
can supply the settings directly or override a file. Use the same flags with `--llm-b-` for B.
The per-seat inference cap defaults to 5000 ms. Zero uses the local fallback on every turn.
`tournament --move-time-ms` still limits the whole turn for both players.
These player options are available for offline games and tournaments. Check with the organizers
before using an external inference service in an official match.

[Algorithms index](README.md) · [Documentation index](../README.md)
