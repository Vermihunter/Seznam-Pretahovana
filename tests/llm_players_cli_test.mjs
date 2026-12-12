import assert from 'node:assert/strict';
import { execFile } from 'node:child_process';
import { once } from 'node:events';
import { mkdtemp, rm, writeFile } from 'node:fs/promises';
import { createServer } from 'node:http';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { promisify } from 'node:util';

const [localGame, tournament, compete] = process.argv.slice(2);
const run = promisify(execFile);
const cwd = await mkdtemp(join(tmpdir(), 'llm-player-cli-'));
const env = { ...process.env, NO_PROXY: '127.0.0.1', no_proxy: '127.0.0.1',
    OPENAI_API_KEY: '', CLIENT_TOKEN: 'fixture-game-token', CLIENT_BASE_URL: 'http://127.0.0.1:1' };
const options = { cwd, env };
const servers = [];

// Two independent Ollama endpoints select opposite ends of the legal list.
async function fixture(model, chooseHole) {
    const calls = [];
    const server = createServer(async (req, res) => {
        assert.equal(req.method, 'POST');
        assert.equal(req.url, '/api/chat');
        assert.equal(req.headers.authorization, undefined);
        let body = '';
        for await (const chunk of req) body += chunk;
        const request = JSON.parse(body);
        assert.equal(request.model, model);
        const state = JSON.parse(request.messages[1].content);
        const hole = chooseHole(state.legal_moves);
        calls.push({ side: state.you_are, hole });
        res.end(JSON.stringify({ done: true, message: { role: 'assistant', content: JSON.stringify({ move: hole }) } }));
    });
    server.listen(0, '127.0.0.1');
    await once(server, 'listening');
    servers.push(server);
    return { calls, endpoint: 'http://127.0.0.1:' + server.address().port };
}

try {
    const a = await fixture('pick-low', holes => holes[0]);
    const b = await fixture('pick-high', holes => holes.at(-1));
    const file = join(cwd, 'b.json');
    await writeFile(file, JSON.stringify({ provider: 'ollama', endpoint: b.endpoint, model: 'pick-high' }));
    const args = ['--player-a', 'llm', '--llm-a-provider', 'ollama', '--llm-a-model', 'pick-low',
        '--llm-a-endpoint', a.endpoint, '--llm-a-budget-ms', '2000',
        '--player-b', 'llm', '--llm-b-config', file, '--llm-b-budget-ms', '3000'];

    const local = await run(localGame, args, options);
    assert.match(local.stdout, /LLMPlayer \(first, x\)/);
    assert.match(local.stdout, /LLMPlayer \(second, o\)/);
    assert.equal(a.calls.length, 17);
    assert.equal(b.calls.length, 16);
    assert.ok(a.calls.every(c => c.side === 'first') && b.calls.every(c => c.side === 'second'));

    a.calls.length = b.calls.length = 0;
    const match = await run(tournament, [...args, '--games', '4', '--threads', '2'], options);
    const report = JSON.parse(match.stdout);
    assert.equal(report.config.a.llm.model, 'pick-low');
    assert.equal(report.config.b.llm.model, 'pick-high');
    assert.equal(report.config.a.llm.budget_ms, 2000);
    assert.equal(report.config.b.llm.budget_ms, 3000);
    assert.ok(!match.stdout.includes(env.CLIENT_TOKEN));
    assert.equal(a.calls.length, 66);
    assert.equal(b.calls.length, 66);
    for (const game of report.games) {
        assert.equal(game.timed_out_by, null);
        assert.equal(game.illegal_move_by, null);
        const legal = [...game.initial_board].flatMap((cell, index) => cell === '.' ? [index] : []);
        for (const move of game.moves) {
            const aMoved = (move.side === 'first') === (game.first_player === 'a');
            assert.equal(move.hole, aMoved ? legal.shift() : legal.pop());
        }
        assert.equal(legal.length, 0);
    }

    // Zero disables inference for this seat and leaves the legal fallback playable.
    await run(localGame, ['--player-a', 'llm', '--llm-a-config', file, '--llm-a-budget-ms', '0'], options);
    assert.equal(b.calls.length, 66);
    await run(tournament, [...args, '--node-limit', '0'], options);
    assert.equal(a.calls.length, 66);
    assert.equal(b.calls.length, 66);
    await run(localGame, ['--player-a', 'llm', '--llm-a-config', file, '--llm-a-model', 'pick-low',
        '--llm-a-endpoint', a.endpoint], options);
    assert.equal(a.calls.length, 83);
    assert.equal(b.calls.length, 66);
    const defaults = await run(localGame, [], options);
    assert.match(defaults.stdout, /RandomPlayer \(first, x\)/);
    assert.match(defaults.stdout, /GreedyPlayer \(second, o\)/);

    await assert.rejects(run(localGame, ['--llm-a-model', 'oops'], options), /requires --player-a llm/);
    await assert.rejects(run(tournament, ['--player-a', 'llm', '--llm-a-config', file,
        '--llm-a-budget-ms', '-1'], options), /Invalid number/);
    await assert.rejects(run(localGame, ['--player-a', 'llm', '--llm-a-model', 'm'], options), /provider/i);
    // Switching from Ollama to OpenAI must also switch away from the old HTTP endpoint.
    await assert.rejects(run(localGame, ['--player-a', 'llm', '--llm-a-config', file, '--llm-a-provider', 'openai'],
        options), error => error.stderr.includes('OPENAI_API_KEY is required'));
    await assert.rejects(run(localGame, ['--player-a', 'llm', '--llm-a-config', file,
        '--llm-a-endpoint', 'http://username:fixture-secret@localhost'], options),
        error => error.code === 1 && !error.stderr.includes('fixture-secret'));
    await assert.rejects(run(compete, ['start', '--confirm-start', '--player', 'llm'], options), /Expected --player/);
} finally {
    for (const server of servers) server.close();
    await rm(cwd, { recursive: true, force: true });
}
