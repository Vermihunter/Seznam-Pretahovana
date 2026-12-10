// Exercise the competition workflow entirely through the local HTTP API.
import assert from 'node:assert/strict';
import { spawn } from 'node:child_process';
import { once } from 'node:events';
import { createInterface } from 'node:readline';
import { setTimeout as sleep } from 'node:timers/promises';

async function exerciseMatch(origin) {
    async function request(path, method = 'GET', body, expectedStatus = 200) {
        const response = await fetch(origin + path, {
            method,
            redirect: 'error',
            headers: { Authorization: 'Bearer test', 'Content-Type': 'application/json' },
            body: body === undefined ? undefined : JSON.stringify(body),
        });
        assert.equal(response.status, expectedStatus, method + ' ' + path);
        return response.json();
    }

    const { holes } = await request('/rules');
    const training = await request('/games', 'POST', {level: 1}, 201);
    const quota = await request('/games', 'POST', {level: 1}, 403);
    assert.equal(quota.error, 'games_used_up');

    const match = await request('/matches', 'POST', undefined, 201);
    const matchPath = '/matches/' + match.id;
    const ids = new Set();
    let opening;
    const stones = {first: 0, second: 0};
    const wins = {first: 0, second: 0};

    for (let i = 0; i < 100; ++i) {
        let {game} = await request(matchPath + '/next', 'POST', undefined, 201);
        const pair = Math.floor(i / 2);
        const side = i % 4 === 0 || i % 4 === 3 ? 'first' : 'second';
        assert.deepEqual(game.match, {id: match.id, pair});
        assert.equal(game.you_are, side);
        assert.equal(game.level, 14);
        assert.ok(!ids.has(game.id));
        ids.add(game.id);

        const moves = game.last_moves.filter(move => move.by === 'opening').map(move => move.hole);
        assert.equal(moves.length, 4);
        if (i % 2 === 0) opening = moves;
        else assert.deepEqual(moves, opening);

        const gamePath = '/games/' + game.id;
        while (game.status === 'playing') {
            const move = {hole: greedyHole(game, holes), ply: game.ply};
            if (i === 0 && game.ply === 4) {
                // The first move is accepted, but the client loses its connection.
                await assert.rejects(request(gamePath + '/moves', 'POST', move), TypeError);
                const stale = await request(gamePath + '/moves', 'POST', move, 409);
                assert.equal(stale.error, 'wrong_ply');
                assert.equal(stale.game.ply, move.ply + 2);
                const details = await request(matchPath);
                assert.equal(details.list[0].game, game.id);
                game = await request(gamePath);
                assert.equal(game.board, stale.game.board);
                assert.deepEqual(game.moves.filter(m => m.by === 'you').map(m => m.hole), [move.hole]);
            } else {
                game = await request(gamePath + '/moves', 'POST', move);
            }
        }
        assert.equal(game.ply, 37);
        const owned = [...game.board].filter(cell => cell === 'x').length;
        assert.equal(game.status, owned >= 19 ? 'won' : 'lost');
        stones[side] += owned;
        if (owned >= 19) ++wins[side];
        if (i % 2 === 1) assert.equal(stones.first + stones.second, 37 * (pair + 1));
    }

    const done = await request(matchPath + '/next', 'POST');
    assert.equal(done.game, null);
    assert.equal(done.match.status, 'finished');
    assert.deepEqual(done.match.games, {total: 100, issued: 100, finished: 100, playing: 0});
    assert.equal(done.match.stones, 1850);
    assert.equal(wins.first + wins.second, 50);
    for (const side of ['first', 'second']) {
        assert.deepEqual(done.match[side], {
            games: 50, won: wins[side], stones: stones[side], avg_stones: stones[side] / 50, lost_on_time: 0,
        });
    }
    const details = await request(matchPath);
    assert.deepEqual(new Set(details.list.map(entry => entry.game)), ids);
    assert.equal(details.list.length, 100);
    const exhausted = await request('/matches', 'POST', undefined, 403);
    assert.equal(exhausted.error, 'matches_used_up');

    // The unused training game has its own deadline and never enters the match score.
    await sleep(Math.max(0, Date.parse(training.deadline) - Date.now() + 10));
    assert.equal((await request('/games/' + training.id)).status, 'lost_on_time');
    const account = await request('/me');
    assert.equal(account.matches, 1);
    assert.equal(account.games, 1);
}

// Match the owl's greedy strategy using the published board and neighbour list.
function greedyHole(game, holes) {
    let best;
    let bestFlips = -1;
    for (const hole of game.legal_moves) {
        const flips = holes[hole].neighbors.filter(enemy =>
            game.board[enemy] === 'o' &&
            holes[enemy].neighbors.filter(n => n === hole || game.board[n] === 'x').length >= 3
        ).length;
        if (flips > bestFlips || (flips === bestFlips && hole < best)) {
            best = hole;
            bestFlips = flips;
        }
    }
    return best;
}

const server = spawn(process.argv[2], ['--env-file', '/dev/null', '--address', '127.0.0.1',
    '--port', '0', '--test-token', 'test', '--opponent', 'greedy'], {
    env: {
        ...Object.fromEntries(Object.entries(process.env).filter(([key]) => !key.startsWith('MOCK_'))),
        MOCK_MOVE_LIMIT_MS: '3000', MOCK_MOVE_GRACE_MS: '0', MOCK_MATCH_WINDOW_MS: '90000',
        MOCK_MAX_GAMES: '1', MOCK_MAX_MATCHES: '1', MOCK_MOVE_FAULTS: 'drop',
    },
    stdio: ['ignore', 'pipe', 'inherit'],
});
const exited = once(server, 'exit');
try {
    const lines = createInterface({input: server.stdout});
    let origin;
    for await (const line of lines) {
        const address = /^Listening on (127\.0\.0\.1:\d+)$/.exec(line);
        if (address) {
            origin = 'http://' + address[1];
            break;
        }
    }
    assert.ok(origin, 'mock server must start on loopback');
    await exerciseMatch(origin);
} finally {
    server.kill('SIGTERM');
    await exited;
}
