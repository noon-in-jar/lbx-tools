from client import Client, initialize, shutdown, server_command
import subprocess
import sys


def test(executable):
    c = Client(executable, "--no-clangd")
    try:
        c.raw(b'{ broken')
        assert c.receive()['error']['code'] == -32700
        c.raw(b'42')
        assert c.receive()['error']['code'] == -32600
        initialize(c)
        assert c.request('not/lbx')['error']['code'] == -32601
        assert c.request('textDocument/semanticTokens/full', {})['error']['code'] == -32602
        c.notify('textDocument/didOpen', {})
        shutdown(c)
    finally:
        c.close()
    # Missing clangd is an optional dependency, not an initialization failure.
    c = Client(executable, '--clangd', 'lbx-test-nonexistent-clangd-executable')
    try:
        cap = initialize(c)
        assert 'hoverProvider' not in cap
        shutdown(c)
    finally:
        c.close()
    help = subprocess.run(server_command(executable, '--help'), capture_output=True, timeout=5)
    assert help.returncode == 0 and not help.stdout and b'Usage:' in help.stderr
    bad = subprocess.run(server_command(executable, '--profile', 'bad'), capture_output=True, timeout=5)
    assert bad.returncode != 0 and not bad.stdout and b'unknown LBX profile' in bad.stderr

    # Unclean exit and EOF in the middle of a frame terminate, never hang.
    for raw in [b'Content-Length: 80\r\n\r\n{', b'Content-Length: 1\r\n',
                b'Content-Length: 33\r\n\r\n{"jsonrpc":"2.0","method":"exit"}']:
        p = subprocess.run(server_command(executable), input=raw, capture_output=True, timeout=5)
        assert p.returncode != 0, p


if __name__ == '__main__':
    test(sys.argv[1])
