import assert from 'node:assert/strict';
import { spawn } from 'node:child_process';
import { once } from 'node:events';
import { createServer } from 'node:http';

const seen = new Map();
const server = createServer(async (req, res) => {
    let body = '';
    for await (const chunk of req) body += chunk;
    const chat = JSON.parse(body);
    assert.equal(req.method, 'POST');
    assert.equal(req.url, '/api/chat');
    assert.equal(req.headers.authorization, undefined);
    assert.deepEqual(chat, {
        model: chat.model, messages: [{role: 'system', content: 'rules'}, {role: 'user', content: 'position'}],
        ...(['effort', 'boolean'].includes(chat.model) ? {think: chat.model === 'effort' ? 'medium' : false} : {}),
        format: {type: 'object', properties: {move: {type: 'integer', enum: [0, 1, 2, 3, 4, 5, 6]}},
                 required: ['move'], additionalProperties: false}, stream: false, options: {temperature: 0.25, num_predict: 20,
                     ...(['effort', 'boolean'].includes(chat.model) ? {top_p: 0.9} : {})},
    });
    seen.set(chat.model, (seen.get(chat.model) ?? 0) + 1);
    const reply = {done: true, message: {role: 'assistant', content: '{"move":3}'}};
    switch (chat.model) {
        case 'dropped': return req.socket.destroy();
        case 'http': return res.writeHead(404).end('{"error":"model missing"}');
        case 'model-error': return res.end('{"error":"load failed"}');
        case 'invalid-json': return res.end('broken');
        case 'incomplete': reply.done = false; break;
        case 'wrong-role': reply.message.role = 'user'; break;
        // Send the first integer outside signed nanoseconds without JavaScript number rounding.
        case 'oversize-duration': return res.end('{"total_duration":9223372036854775808,"done":true,"message":{"role":"assistant","content":"ok"}}');
        case 'bad-metrics': reply.eval_count = -1; break;
        case 'deadline': case 'cancel': return;
        case 'success': Object.assign(reply, {total_duration: 123000000, load_duration: 12, prompt_eval_duration: 34, eval_duration: 56, prompt_eval_count: 12, eval_count: 4}); break;
        case 'minimal': case 'after-cancel': case 'effort': case 'boolean': break;
        default: throw new Error('Unexpected request model ' + chat.model);
    }
    res.end(JSON.stringify(reply));
});
server.listen(0, '127.0.0.1');
await once(server, 'listening');
try {
    const child = spawn(process.argv[2], [], {stdio: 'inherit', env: {
        ...process.env, OLLAMA_FIXTURE_URL: 'http://127.0.0.1:' + server.address().port + '/',
    }});
    const [code] = await once(child, 'exit');
    assert.equal(code, 0);
    for (const [model, count] of seen) assert.equal(count, 1, model + ' retried');
} finally {
    server.close();
    server.closeAllConnections();
}
