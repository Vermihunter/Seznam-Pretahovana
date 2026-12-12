import assert from 'node:assert/strict';
import { execFile } from 'node:child_process';
import { once } from 'node:events';
import { mkdtemp, readFile, rm, writeFile } from 'node:fs/promises';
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
        if (model === 'mixed') {
            if (calls.length === 1) return res.writeHead(500).end('{"error":"private-error-fixture"}');
            if (calls.length === 2) return res.end('{"done":true,"message":{"role":"assistant","content":"private-reply-fixture"}}');
            if (calls.length === 3) return res.end('{"done":true,"message":{"role":"assistant","content":"{\\"move\\":99}"}}');
        }
        const usage = model === 'pick-high' ? { prompt_eval_count: 0, eval_count: 4, total_duration: 2000000 } : {};
        res.end(JSON.stringify({ done: true, ...usage, message: { role: 'assistant', content: JSON.stringify({ move: hole }) } }));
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
    assert.match(local.stdout, /17\/17 model moves, 0 fallbacks/);
    assert.match(local.stdout, /16\/16 model moves, 0 fallbacks/);
    assert.equal(a.calls.length, 17);
    assert.equal(b.calls.length, 16);
    assert.ok(a.calls.every(c => c.side === 'first') && b.calls.every(c => c.side === 'second'));

    a.calls.length = b.calls.length = 0;
    const pricing = { input_usd_per_million: 1.5, output_usd_per_million: 2.5 };
    await writeFile(file, JSON.stringify({ provider: 'ollama', endpoint: b.endpoint, model: 'pick-high',
        temperature: 0, max_output_tokens: 32, think: false, pricing }));
    const match = await run(tournament, [...args, '--games', '4', '--threads', '2'], options);
    const report = JSON.parse(match.stdout);
    assert.equal(report.config.a.llm.model, 'pick-low');
    assert.equal(report.config.b.llm.model, 'pick-high');
    assert.equal(report.config.a.llm.budget_ms, 2000);
    assert.equal(report.config.b.llm.budget_ms, 3000);
    assert.deepEqual(report.config.b.llm.pricing, pricing);
    assert.equal(report.config.b.llm.prompt_version, 'rules-v1');
    assert.equal(report.config.b.llm.temperature, 0);
    assert.equal(report.config.b.llm.think, false);
    assert.equal(report.config.b.llm.max_output_tokens, 32);
    assert.equal(report.statistics.a.llm.requests, 66);
    assert.equal(report.statistics.a.llm.model_move_fraction, 1);
    assert.equal(report.statistics.a.llm.input_tokens, null);
    assert.equal(report.statistics.a.llm.estimated_cost_usd, null);
    assert.equal(report.statistics.b.llm.input_tokens, 0);
    assert.equal(report.statistics.b.llm.output_tokens, 264);
    assert.ok(Math.abs(report.statistics.b.llm.estimated_cost_usd - 0.00066) < 1e-12);
    assert.ok(!match.stdout.includes(env.CLIENT_TOKEN));
    assert.equal(a.calls.length, 66);
    assert.equal(b.calls.length, 66);
    for (const game of report.games) {
        assert.equal(game.timed_out_by, null);
        assert.equal(game.illegal_move_by, null);
        const legal = [...game.initial_board].flatMap((cell, index) => cell === '.' ? [index] : []);
        for (const move of game.moves) {
            const aMoved = (move.side === 'first') === (game.first_player === 'a');
            assert.equal(move.llm.source, 'model');
            assert.equal(move.llm.fallback_reason, null);
            assert.ok(move.llm.request_latency_ms > 0);
            assert.equal(move.llm.provider_error, null);
            assert.equal(move.llm.input_tokens, aMoved ? null : 0);
            assert.equal(move.llm.output_tokens, aMoved ? null : 4);
            if (aMoved) assert.equal(move.llm.estimated_cost_usd, null);
            else assert.ok(Math.abs(move.llm.estimated_cost_usd - 0.00001) < 1e-12);
            assert.equal(move.hole, aMoved ? legal.shift() : legal.pop());
        }
        assert.equal(legal.length, 0);
    }

    // Zero disables inference for this seat and leaves the legal fallback playable.
    const skipped = await run(localGame, ['--player-a', 'llm', '--llm-a-config', file, '--llm-a-budget-ms', '0',
        '--output', 'skipped.json'], options);
    assert.match(skipped.stdout, /0\/17 model moves, 17 fallbacks/);
    const skippedReport = JSON.parse(await readFile(join(cwd, 'skipped.json'), 'utf8'));
    assert.equal(skippedReport.statistics.a.llm.deadlines, 17);
    assert.equal(skippedReport.statistics.a.llm.requests, 0);
    assert.equal(skippedReport.statistics.a.llm.input_tokens, 0);
    assert.equal(skippedReport.statistics.a.llm.estimated_cost_usd, 0);
    assert.equal(skippedReport.games[0].moves[0].llm.request_latency_ms, null);
    assert.equal(skippedReport.games[0].moves[0].llm.fallback_reason, 'deadline_exceeded');
    assert.ok(!('llm' in skippedReport.games[0].moves[1]));
    const mixed = await fixture('mixed', holes => holes[0]);
    const faults = await run(tournament, ['--player-a', 'llm', '--llm-a-config', file,
        '--llm-a-model', 'mixed', '--llm-a-endpoint', mixed.endpoint], options);
    assert.ok(!faults.stdout.includes('private-error-fixture') && !faults.stdout.includes('private-reply-fixture'));
    const faultReport = JSON.parse(faults.stdout);
    const stats = faultReport.statistics.a.llm;
    assert.equal(stats.requests, 33);
    assert.equal(stats.fallback_moves, 3);
    assert.equal(stats.invalid_responses, 2);
    assert.equal(stats.provider_errors, 1);
    assert.equal(stats.model_move_fraction, 30 / 33);
    assert.equal(stats.estimated_cost_usd, null);
    const decisions = faultReport.games[0].moves.filter(move => move.llm).map(move => move.llm);
    assert.equal(decisions[0].provider_error, 'http_error');
    assert.equal(decisions[0].fallback_reason, 'http_error');
    assert.equal(decisions[1].fallback_reason, 'invalid_json');
    assert.equal(decisions[2].fallback_reason, 'illegal_move');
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
    await writeFile(file, JSON.stringify({ provider: 'ollama', endpoint: b.endpoint, model: 'pick-high' }));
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
