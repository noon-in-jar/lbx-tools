const fs = require('node:fs');
const path = require('node:path');

const source = path.resolve(__dirname, '../build/wasm');
const bin = path.resolve(__dirname, '../bin');
fs.mkdirSync(bin, { recursive: true });
const launcher = fs.readFileSync(path.join(source, 'lbx-lsp.cjs'), 'utf8');
fs.writeFileSync(path.join(bin, 'lbx-lsp.cjs'), '#!/usr/bin/env node\n' + launcher, { mode: 0o755 });
fs.copyFileSync(path.join(source, 'lbx-lsp.wasm'), path.join(bin, 'lbx-lsp.wasm'));
fs.cpSync(path.join(source, 'clangd'), path.join(bin, 'clangd'), { recursive: true });
