// Cross-check the real CLI's summary against the loopback server's game histories.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';

const [summaryPath, limitText] = process.argv.slice(2);
const score = JSON.parse(readFileSync(summaryPath, 'utf8'));
const origin = new URL(process.env.CLIENT_BASE_URL);
assert.equal(origin.hostname, '127.0.0.1');

async function get(path) {
    const response = await fetch(new URL(path, origin), {
        headers: { Authorization: 'Bearer ' + process.env.CLIENT_TOKEN },
        redirect: 'error',
    });
    assert.equal(response.status, 200, path);
    return response.json();
}

const match = await get('/matches/' + encodeURIComponent(score.match_id));
assert.deepEqual(score.games, {total: 100, issued: 100, finished: 100, playing: 0});
assert.equal(match.list.length, 100);
assert.equal(new Set(match.list.map(entry => entry.game)).size, 100);

const pairs = Array.from({length: 50}, () => new Map());
const totals = {first: {stones: 0, won: 0}, second: {stones: 0, won: 0}};
const events = [];
for (const entry of match.list) {
    const game = await get('/games/' + encodeURIComponent(entry.game));
    assert.deepEqual(game.match, {id: score.match_id, pair: entry.pair});
    assert.equal(game.you_are, entry.you_are);
    const opening = game.moves.filter(move => move.by === 'opening').map(move => move.hole);
    assert.equal(opening.length, 4);
    const pair = pairs[entry.pair];
    assert.ok(pair && !pair.has(game.you_are), 'Each pair has two distinct sides');
    pair.set(game.you_are, opening);

    assert.match(game.board, /^[xo]{37}$/);
    const stones = [...game.board].filter(cell => cell === 'x').length;
    assert.equal(entry.stones, stones);
    const won = stones > 18;
    assert.equal(game.status, won ? 'won' : 'lost');
    totals[game.you_are].stones += stones;
    if (won) ++totals[game.you_are].won;

    const start = Date.parse(game.created_at);
    const finish = Date.parse(game.finished_at);
    assert.ok(start < finish, 'Expected a measurable game lifetime');
    events.push({time: start, delta: 1}, {time: finish, delta: -1});
}

for (const pair of pairs) {
    assert.equal(pair.size, 2);
    assert.deepEqual(pair.get('first'), pair.get('second'));
}
for (const side of ['first', 'second']) {
    const {stones, won} = totals[side];
    assert.deepEqual(score[side], {games: 50, stones, won, lost_on_time: 0, avg_stones: stones / 50});
}
assert.equal(score.stones, totals.first.stones + totals.second.stones);

// Timestamps have millisecond precision. A handoff in the same tick counts as one slot.
events.sort((a, b) => a.time - b.time || a.delta - b.delta);
let active = 0, peak = 0;
for (const {delta} of events) {
    active += delta;
    peak = Math.max(peak, active);
}
assert.equal(active, 0);
assert.ok(peak >= 2 && peak <= Number(limitText), 'Unexpected peak concurrent games: ' + peak);
