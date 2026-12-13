# Play a competition match

## Start a match

To play a competition match, set the client URL and token for the intended server in
`.env.client.local`. Starting a match consumes one attempt. The client checks the quota
and saves the match ID before playing. Choose a fresh checkpoint filename for each match.

```sh
./build/app/compete/compete start --confirm-start --checkpoint match.json --player greedy --concurrency 4
```

## Resume and read the score

To continue after an interruption, resume the saved ID against the same server:

```sh
./build/app/compete/compete resume "$(jq -er .match_id match.json)" --concurrency 4
```

Both commands print the server's score as JSON, including total stones and results by side.

[Competition index](README.md) · [Documentation index](../README.md)
