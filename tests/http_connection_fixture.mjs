// Expose the connection identity and a stalled response to the C++ transport tests.
import { createServer } from 'node:http';
import { createServer as createTlsServer } from 'node:https';
import { execFileSync, spawn } from 'node:child_process';
import { mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { once } from 'node:events';

const server = createServer(async (request, response) => {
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

    await Promise.all([server, tls].map(listener => {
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
            TEST_CONNECTION_URL: 'http://127.0.0.1:' + server.address().port,
            TEST_UNTRUSTED_URL: 'https://127.0.0.1:' + tls.address().port,
            no_proxy: '127.0.0.1', NO_PROXY: '127.0.0.1',
        },
    });
    const [code] = await once(child, 'exit');
    process.exitCode = code ?? 1;
} finally {
    server.closeAllConnections();
    server.close();
    tls?.closeAllConnections();
    tls?.close();
    rmSync(directory, {recursive: true, force: true});
}
