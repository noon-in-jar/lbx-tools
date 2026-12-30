'use strict';
const fs = require('node:fs');
const path = require('node:path');
const { Worker, workerData, parentPort } = require('node:worker_threads');
const { args, pthread } = workerData;

// Supply the browser worker primitives expected by the pinned Emscripten core.
// The only WASM bytes available to its loader are the packaged local file.
globalThis.fetch = async () => new Response(fs.readFileSync(path.join(__dirname, 'clangd.wasm')), {
    headers: { 'Content-Type': 'application/wasm' }
});
globalThis.Worker = class extends Worker {
    constructor() {
        super(__filename, { workerData: { pthread: true } });
        this.on('message', data => this.onmessage({ data }));
    }
};
if (pthread) {
    globalThis.name = 'em-pthread';
    globalThis.self = globalThis;
    globalThis.WorkerGlobalScope = true;
    globalThis.location = { href: 'file:///clangd.js' };
    globalThis.postMessage = data => parentPort.postMessage(data);
    parentPort.on('message', data => self.onmessage({ data }));
    require('./clangd.js');
    return;
}

const messageBuf = [];
parentPort.on('message', message => messageBuf.push(message));

// The core emits LSP framing one byte at a time. Decode only complete bodies.
let header = '', body, offset = 0;
function stdout(byte) {
    if (!body) {
        header += String.fromCharCode(byte);
        if (header.endsWith('\r\n\r\n')) {
            body = Buffer.allocUnsafe(Number(/Content-Length: *(\d+)/i.exec(header)[1]));
            header = '';
        }
    } else {
        body[offset++] = byte;
        if (offset === body.length) {
            const message = JSON.parse(body.toString());
            body = undefined;
            offset = 0;
            if (message.method && message.id !== undefined) {
                const result = message.method === 'workspace/configuration'
                    ? message.params.items.map(() => null) : null;
                messageBuf.push({ jsonrpc: '2.0', id: message.id, result });
            } else parentPort.postMessage(message);
        }
    }
}

function preRun({ FS }) {
    FS.init(() => null, stdout, byte => fs.writeSync(2, Buffer.from([byte])));
    // Materialize requested project files on demand. All writes stay in MEMFS.
    const ops = FS.root.node_ops;
    const missing = ops.lookup;
    ops.lookup = (parent, name) => {
        const file = path.posix.join(FS.getPath(parent), name);
        try {
            const stat = fs.statSync(file);
            if (stat.isDirectory()) return ops.mknod(parent, name, 0o40755, 0);
            if (stat.isFile() && stat.size <= 32 * 1024 * 1024) {
                const contents = fs.readFileSync(file);
                const node = ops.mknod(parent, name, 0o100644, 0);
                node.contents = contents;
                node.usedBytes = contents.length;
                return node;
            }
        } catch { /* Missing or inaccessible host file. */ }
        return missing(parent, name);
    };
}

require('./clangd.js')({ arguments: args, messageBuf, preRun }).catch(error => {
    fs.writeSync(2, 'clangd WASM: ' + error + '\n');
    process.exit(1);
});
