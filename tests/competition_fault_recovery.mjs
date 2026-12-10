// Exercise two real compete processes against the same authoritative match.
import assert from 'node:assert/strict';
import { execFile, spawn } from 'node:child_process';
import { once } from 'node:events';
import { mkdtemp, readFile, rm } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { createInterface } from 'node:readline';
import { setTimeout as sleep } from 'node:timers/promises';
import { promisify } from 'node:util';

const [serverBin, competeBin] = process.argv.slice(2);
const run = promisify(execFile);
const cwd = await mkdtemp(join(tmpdir(), 'competition-faults-'));
const token = 'loopback-test';
const env = Object.fromEntries(Object.entries(process.env)
    .filter(([key]) => !key.startsWith('CLIENT_') && !key.startsWith('MOCK_')));
const server = spawn(serverBin, ['--address', '127.0.0.1', '--port', '0', '--env-file', '/dev/null',
    '--test-token', token, '--move-limit-ms', '3000', '--move-grace-ms', '0'], {
    cwd, stdio: ['ignore', 'pipe', 'inherit'], env: {...env, MOCK_MAX_MATCHES: '2',
        MOCK_MOVE_FAULTS: 'drop,unavailable,unavailable', MOCK_DELAY_SEED: '109',
        MOCK_DELAY_SPIKE_PERCENT: '20', MOCK_DELAY_SPIKE_MS: '4'},
});
const exited = once(server, 'exit');

async function exercise(origin) {
    const clientEnv = {...env, CLIENT_TOKEN: token, CLIENT_BASE_URL: origin,
        CLIENT_SUBMIT_RESERVE_MS: '250', no_proxy: '127.0.0.1', NO_PROXY: '127.0.0.1'};
    const compete = (...args) => run(competeBin, args, {cwd, env: clientEnv, timeout: 30000});

    async function request(path, method = 'GET') {
        const response = await fetch(origin + path, {method, redirect: 'error',
            headers: {Authorization: 'Bearer ' + token}});
        assert.ok(response.ok, method + ' ' + path + ' returned ' + response.status);
        return response.json();
    }

    // The first move is accepted but its reply is lost. Both attempts at the next move get 503.
    await assert.rejects(compete('start', '--confirm-start', '--concurrency', '1'), error =>
        error.code === 1 && error.stderr.includes('HTTP 503'));
    const {match_id: id} = JSON.parse(await readFile(join(cwd, 'match.json'), 'utf8'));
    const path = '/matches/' + encodeURIComponent(id);
    const interrupted = await request(path);
    assert.equal(interrupted.list.length, 1);
    const first = interrupted.list[0].game;
    const gamePath = '/games/' + encodeURIComponent(first);
    const log = await readFile(join(cwd, 'logs', 'game-' + first + '.jsonl'), 'utf8');
    const failures = log.trim().split('\n').map(line => JSON.parse(line))
        .filter(event => event.event === 'submission_failed');
    assert.deepEqual(failures.map(event => event.reason), ['transport_error', 'http_error', 'http_error']);
    const game = await request(gamePath);
    assert.equal(game.moves[failures[0].ply].hole, failures[0].hole);
    assert.deepEqual(game.moves.filter(move => move.by === 'you').map(move => move.hole), [failures[0].hole]);

    // Leave this game unattended until its published deadline, then stage a live game for resume.
    await sleep(Math.max(0, Date.parse(game.deadline) - Date.now()) + 25);
    const expired = await request(gamePath);
    assert.equal(expired.status, 'lost_on_time');
    assert.ok(expired.stones.you > 0, 'Timeout must override a nonzero board score');
    const {game: live} = await request(path + '/next', 'POST');
    assert.equal(live.status, 'playing');
    const {stdout} = await compete('resume', id, '--concurrency', '4');
    const score = JSON.parse(stdout);
    assert.equal(score.match_id, id);
    assert.equal(score.status, 'finished');
    assert.deepEqual(score.games, {total: 100, issued: 100, finished: 100, playing: 0});

    const {list} = await request(path);
    assert.equal(list.length, 100);
    assert.equal(new Set(list.map(entry => entry.game)).size, 100);
    const timeouts = list.filter(entry => entry.status === 'lost_on_time');
    assert.deepEqual(timeouts.map(entry => [entry.game, entry.stones]), [[first, 0]]);
    assert.ok(list.some(entry => entry.game === live.id && ['won', 'lost'].includes(entry.status)));
    assert.equal(score.first.lost_on_time + score.second.lost_on_time, 1);
    assert.equal(score.stones, list.reduce((sum, entry) => sum + entry.stones, 0));
    assert.equal((await request('/me')).matches, 1);
}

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
    assert.ok(origin, 'Expected a loopback mock server');
    await exercise(origin);
} finally {
    server.kill('SIGTERM');
    await exited;
    await rm(cwd, {recursive: true, force: true});
}
