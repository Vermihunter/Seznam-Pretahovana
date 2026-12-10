// Expose the connection identity and a stalled response to the C++ transport tests.
import assert from 'node:assert/strict';
import { createServer } from 'node:http';
import { createServer as createTlsServer } from 'node:https';
import { execFileSync, spawn } from 'node:child_process';
import { mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { once } from 'node:events';

function fixture(name) {
    return JSON.parse(readFileSync(new URL('./fixtures/protocol/' + name + '.json', import.meta.url)));
}
const training = fixture('game');
const match = fixture('match');
const issued = fixture('next').game;
const details = game => ({...game, moves: game.last_moves, created_at: match.created_at,
                          think_ms: {total: 0, max: 0}});
let trainingPosts = 0;
let nextPosts = 0;
let droppedMoves = 0;
const matchPosts = new Map();
let redirectedRequests = 0;
const otherOrigin = createServer((_request, response) => {
    ++redirectedRequests;
    response.end();
});
const server = createServer(async (request, response) => {
    const url = new URL(request.url, 'http://localhost');
    if (url.pathname === '/games' && request.method === 'POST') {
        ++trainingPosts;
        request.resume();
        await once(request, 'end');
        return request.socket.destroy();
    }
    if (url.pathname === '/games' && request.method === 'GET') {
        assert.equal(url.searchParams.get('level'), '5');
        const cursor = url.searchParams.get('before');
        const old = {...details(training), id: 'existing'};
        if (cursor === null) {
            return response.end(JSON.stringify({games: trainingPosts ? [details(training)] : [], next: 'older+/='}));
        }
        assert.equal(cursor, 'older+/=');
        return response.end(JSON.stringify({games: [old], next: null}));
    }
    if (url.pathname === '/games/' + training.id) return response.end(JSON.stringify(details(training)));
    if (url.pathname === '/games/' + issued.id) return response.end(JSON.stringify(details(issued)));
    if (url.pathname === '/matches/' + match.id + '/next' && request.method === 'POST') {
        ++nextPosts;
        return request.socket.destroy();
    }
    if (url.pathname === '/matches/' + match.id) {
        const list = [...match.list];
        if (nextPosts) list.push({game: issued.id, pair: 2, you_are: issued.you_are, status: 'playing', stones: null});
        return response.end(JSON.stringify({...match, list}));
    }
    if (request.url === '/creation-counts') return response.end([trainingPosts, nextPosts].join(','));
    const token = request.headers.authorization;
    const posts = matchPosts.get(token) ?? 0;
    if (request.url === '/matches' && request.method === 'GET') {
        const matches = [];
        if (posts && token === 'Bearer single-match') matches.push(match);
        if (posts && token === 'Bearer competing-matches') matches.push(match, {...match, id: 'another'});
        return response.end(JSON.stringify({matches, max_matches: 2}));
    }
    if (request.url === '/matches' && request.method === 'POST') {
        matchPosts.set(token, posts + 1);
        return request.socket.destroy();
    }
    if (request.url === '/dropped-matches') return response.end(String(posts));
    if (request.url === "/games/drop-test/moves") {
        ++droppedMoves;
        request.resume();
        await once(request, "end");
        request.socket.destroy();
        return;
    }
    if (request.url === "/dropped-moves") return response.end(String(droppedMoves));
    if (request.url === '/redirect') {
        response.writeHead(307, {Location: 'http://127.0.0.1:' + otherOrigin.address().port + '/'});
        return response.end();
    }
    if (request.url === '/redirect-count') return response.end(String(redirectedRequests));
    if (request.url === '/inspect') {
        const headers = request.headers;
        const authorized = headers.authorization === 'Bearer fixture-token';
        assert.equal(headers.accept, 'application/json');
        assert.equal(headers['user-agent'], 'fixture-client');
        if (headers.authorization && !authorized) return response.writeHead(401).end();
        let body = '';
        for await (const chunk of request) body += chunk;
        response.end([request.method, authorized ? 'authenticated' : 'public',
                      headers['content-type'] ?? '', body].join('|'));
        return;
    }
    if (request.url === '/stall') return;
    response.end(String(request.socket.remotePort));
});
const directory = mkdtempSync(join(tmpdir(), 'transport-tls-'));
let tls;
try {
    execFileSync('openssl', ['req', '-x509', '-newkey', 'rsa:2048', '-nodes', '-days', '1',
        '-subj', '/CN=localhost', '-addext', 'subjectAltName=IP:127.0.0.1',
        '-keyout', 'key.pem', '-out', 'cert.pem'], {cwd: directory, stdio: 'ignore'});
    tls = createTlsServer({
        key: readFileSync(join(directory, 'key.pem')),
        cert: readFileSync(join(directory, 'cert.pem')),
    }, (_request, response) => response.end('ok'));

    await Promise.all([server, tls, otherOrigin].map(listener => {
        listener.listen(0, '127.0.0.1');
        return once(listener, 'listening');
    }));
    writeFileSync(join(directory, '.env.client.local'),
        'CLIENT_CONNECT_TIMEOUT_MS=850\nCLIENT_REQUEST_TIMEOUT_MS=9000\n');
    const env = {...process.env};
    delete env.CLIENT_CONNECT_TIMEOUT_MS;
    const child = spawn(process.argv[2], ['--gtest_filter=HttpConnectionTest.*'], {
        stdio: 'inherit',
        cwd: directory,
        env: {
            ...env,
            CLIENT_REQUEST_TIMEOUT_MS: '200',
            CLIENT_BASE_URL: 'http://127.0.0.1:' + server.address().port + '/',
            CLIENT_TOKEN: 'fixture-token', CLIENT_USER_AGENT: 'fixture-client',
            TEST_CONNECTION_URL: 'http://127.0.0.1:' + server.address().port,
            TEST_UNTRUSTED_URL: 'https://127.0.0.1:' + tls.address().port,
            no_proxy: '127.0.0.1', NO_PROXY: '127.0.0.1',
        },
    });
    const [code] = await once(child, 'exit');
    process.exitCode = code ?? 1;
} finally {
    otherOrigin.closeAllConnections();
    otherOrigin.close();
    server.closeAllConnections();
    server.close();
    tls?.closeAllConnections();
    tls?.close();
    rmSync(directory, {recursive: true, force: true});
}
