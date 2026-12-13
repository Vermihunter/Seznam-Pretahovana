# Evaluate a candidate

## Run the paired tournament

`nn-evaluate` runs offline in a LibTorch build. The candidate plays the frozen
champion, capture-guided classical MCTS, and depth-four material-plus-vulnerability
alpha-beta. Each plays both seats on the same eligible boards from the v1
held-out fixture. The replay history excludes training openings, including
evicted games and rotated or reflected copies. For weights pretrained outside
that replay, pass each upstream dataset with `--exclude-dataset`.

After the [CPU reinforcement example](reinforcement-experiment.md), evaluate its first candidate against the initial champion:

```bash
./build-neural/app/nn-evaluate/nn-evaluate \
  --candidate runs/smoke/run/iteration-1/candidate.pt --champion runs/smoke/run/initial.pt \
  --replay runs/smoke/replay \
  --pairs 4 --simulations 64 --node-limit 500 --device cpu > evaluation.json
```

## Compare equal search budgets

Four pairs give eight games per opponent. Neural search chooses by visits and
uses zero root noise. The three MCTS players share the simulation cap and exact
endgame threshold. All four players share the node cap and optional move deadline.
Fixed-work evaluation is the default. Adding a deadline makes scores sensitive
to machine load.

## Read scores and margins

The JSON report records both checkpoint IDs and payload checksums, search settings,
opening boards, scores by seat, wins, timeouts and mean move latency. Each pair's
margin is the candidate's awarded stones minus the opponent's, averaged over
the two seats. Positive margins favor the candidate. A timed-out player receives
zero awarded stones. Keep the report with the candidate for the promotion decision.

[Training index](README.md) · [Documentation index](../README.md)
