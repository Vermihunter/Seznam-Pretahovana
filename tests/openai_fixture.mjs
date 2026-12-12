import assert from 'node:assert/strict';
import { execFileSync, spawn } from 'node:child_process';
import { once } from 'node:events';
import { mkdtempSync, readFileSync, rmSync } from 'node:fs';
import { createServer } from 'node:https';
import { tmpdir } from 'node:os';
import { join } from 'node:path';

const directory = mkdtempSync(join(tmpdir(), 'openai-provider-'));
let server;
try {
    execFileSync('openssl', ['req', '-x509', '-newkey', 'rsa:2048', '-nodes', '-days', '1',
        '-subj', '/CN=localhost', '-addext', 'subjectAltName=IP:127.0.0.1',
        '-keyout', 'key.pem', '-out', 'cert.pem'], {cwd: directory, stdio: 'ignore'});
    const ca = join(directory, 'cert.pem');
    server = createServer({cert: readFileSync(ca), key: readFileSync(join(directory, 'key.pem'))}, async (req, res) => {
        assert.equal(req.method, 'POST');
        assert.equal(req.url, '/v1/responses');
        assert.equal(req.headers.authorization, 'Bearer fixture-openai');
        let body = '';
        for await (const chunk of req) body += chunk;
        const payload = JSON.parse(body);
        const [rules, state] = payload.input;
        assert.equal(rules.role, 'system');
        assert.match(rules.content, /Přetahovaná rules-v1/);
        assert.equal(state.role, 'user');
        assert.deepEqual(payload.text.format, {
            type: 'json_schema', name: 'move', strict: true,
            schema: {type: 'object', additionalProperties: false, required: ['move'],
                properties: {move: {type: 'integer', enum: JSON.parse(state.content).legal_moves}}},
        });
        assert.equal(payload.max_output_tokens, 128);
        assert.equal(payload.store, false);
        const message = {type: 'message', role: 'assistant', status: 'completed',
            content: [{type: 'output_text', text: '{"move":3}'}]};
        const response = {status: 'completed', output: [{type: 'reasoning', summary: []}, message],
            usage: {input_tokens: 51, output_tokens: 7}};
        switch (payload.model) {
            case 'success': break;
            case 'partial-usage': response.usage = {output_tokens: 0}; break;
            case 'occupied': message.content[0].text = '{"move":0}'; break;
            case 'refused': message.content = [{type: 'refusal', refusal: 'fixture-openai'}]; break;
            case 'incomplete': response.status = 'incomplete'; response.incomplete_details = {reason: 'max_output_tokens'};
                response.usage.output_tokens = 128; break;
            case 'failed': response.status = 'failed'; response.error = {message: 'fixture-openai'}; break;
            case 'unsupported-option':
                assert.equal(payload.temperature, 0.4);
                assert.equal(payload.top_p, 0.9);
                assert.deepEqual(payload.reasoning, {effort: 'high'});
                return res.writeHead(400).end(JSON.stringify({error: {code: 'unsupported_value',
                    param: 'temperature', message: 'fixture-openai'}}));
            case 'unauthorized': return res.writeHead(401).end('{"error":{"message":"bad key fixture-openai"}}');
            case 'bad-envelope': return res.end('not JSON');
            case 'empty': response.output = []; break;
            case 'stall': return;
            default: throw new Error('Unexpected fixture model');
        }
        res.end(JSON.stringify(response));
    });
    server.listen(0, '127.0.0.1');
    await once(server, 'listening');
    const child = spawn(process.argv[2], [], {stdio: 'inherit', env: {...process.env,
        OPENAI_API_KEY: 'fixture-openai', CLIENT_TOKEN: 'fixture-game', OPENAI_FIXTURE_CA: ca,
        OPENAI_FIXTURE_ORIGIN: 'https://127.0.0.1:' + server.address().port, NO_PROXY: '127.0.0.1', no_proxy: '127.0.0.1'}});
    const [exitCode] = await once(child, 'exit');
    assert.equal(exitCode, 0);
} finally {
    server?.close();
    server?.closeAllConnections();
    rmSync(directory, {recursive: true, force: true});
}
