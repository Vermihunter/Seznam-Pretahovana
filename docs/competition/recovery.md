# Reconcile a move or recover a match

## Did the move land?

A move POST includes the game ID, hole and original ply. After a lost or malformed reply, the client fetches the game. For a wrong-ply conflict, it can use the snapshot attached to the error. [Move recovery](../../src/http/competition/move_recovery.cpp)

| Recovered state | Client action |
| --- | --- |
| Same game and seat, later ply or terminal position | Continue from the server snapshot. The submission is resolved. |
| Same ply and board, hole still legal, both deadlines still open | Retry the original move once. |
| Different game or seat, older ply, or retry conditions unmet | Report the failure. |

## Did the server create a game or match?

Before a creation or issuance POST, the client records the relevant IDs. After an ambiguous reply it compares the updated listing with that snapshot. A single new ID can identify the result. Multiple candidates, disappearing IDs or a failed lookup leave the outcome ambiguous. [Creation reconciliation](../../src/http/client/reconciliation.hpp) · [Match issuance](../../src/http/client/match.cpp)

## Resume by match ID

The client reserves a checkpoint path before creating a match and publishes the returned ID before starting workers. If creation is uncertain, it retains the pending directory. Check the server’s match list to establish which ID to resume before spending another attempt. [Checkpoint handling](../../src/http/competition/match_checkpoint.cpp)

On resume, the client fetches the saved match, queues its playing games first, then requests new ones. A finished match returns its score immediately. [Resume command](competition-match.md#resume-and-read-the-score) · [Remote match runner](../../src/http/competition/remote_match.cpp)
