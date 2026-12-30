'use strict';
// Keep editor input available even if clangd fails to load or exits.
const { Worker, workerData } = require('node:worker_threads');
const fs = require('node:fs');
const path = require('node:path');
const { port, signal, args } = workerData;

function send(message) {
    port.postMessage(message);
    Atomics.add(signal, 0, 1);
    Atomics.notify(signal, 0);
}

const clangd = new Worker(path.join(__dirname, 'worker.cjs'), { workerData: { args } });
clangd.on('message', send);
clangd.on('error', error => fs.writeSync(2, 'clangd WASM: ' + error + '\n'));
clangd.on('exit', () => send({ failed: true }));

port.on('message', message => {
    if (message.read) {
        const buffer = Buffer.allocUnsafe(65536);
        fs.read(0, buffer, 0, buffer.length, null, (error, size) => {
            send({ input: buffer.subarray(0, error ? 0 : size) });
        });
    } else {
        clangd.postMessage(message);
    }
});
