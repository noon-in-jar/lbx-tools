'use strict';
// LBX's synchronous message loop must wake for either editor input or an
// unsolicited clangd diagnostic. Only the worker runs an async event loop.
const { Worker, MessageChannel, receiveMessageOnPort } = require('node:worker_threads');
const fs = require('node:fs');
const path = require('node:path');
const signal = new Int32Array(new SharedArrayBuffer(4));
let worker, port, failed = false, pendingRead = false, requestId = 0;
let bytes = Buffer.alloc(0);
const diagnostics = [];

function start(args) {
    const { port1, port2 } = new MessageChannel();
    port = port1;
    worker = new Worker(path.join(__dirname, 'io.cjs'), {
        workerData: { port: port2, signal, args }, transferList: [port2]
    });
    worker.unref();
}

function receive(deadline) {
    for (;;) {
        const count = Atomics.load(signal, 0);
        const packet = receiveMessageOnPort(port);
        if (packet) {
            if (packet.message.failed) failed = true;
            return packet.message;
        }
        const remaining = deadline - Date.now();
        if (remaining <= 0) return null;
        Atomics.wait(signal, 0, count, remaining);
    }
}

function rpc(method, params, timeout) {
    if (failed) return null;
    const id = timeout ? ++requestId : undefined;
    port.postMessage({ jsonrpc: '2.0', method, params, id });
    if (!timeout) return null;
    const deadline = Date.now() + timeout;
    while (Date.now() < deadline) {
        const message = receive(deadline);
        if (!message || message.failed) break;
        if (message.method === 'textDocument/publishDiagnostics') diagnostics.push(message.params);
        if (message.id === id) return message.result ?? null;
    }
    port.postMessage({ jsonrpc: '2.0', method: '$/cancelRequest', params: { id } });
    return null;
}

function read(target) {
    while (!bytes.length) {
        if (diagnostics.length) return diagnostics.shift();
        if (!worker) {
            const buffer = Buffer.allocUnsafe(65536);
            bytes = buffer.subarray(0, fs.readSync(0, buffer));
        } else {
            if (!pendingRead) port.postMessage({ read: true });
            pendingRead = true;
            const message = receive(Infinity);
            if (message.method === 'textDocument/publishDiagnostics') return message.params;
            if (!message.input) continue;
            pendingRead = false;
            bytes = message.input;
        }
        if (!bytes.length) return 0;
    }
    const size = Math.min(bytes.length, target.length);
    target.set(bytes.subarray(0, size));
    bytes = bytes.subarray(size);
    return size;
}

module.exports = { start, rpc, read };
