"""Exercise the executable using real LSP/JSON-RPC messages over pipes."""
import json
import queue
import subprocess
import sys
import threading


def server_command(executable, *args):
    if executable.endswith('.cjs'):
        return ['node', executable, *args]
    return [executable, *args]


class Client:
    def __init__(self, executable, *args):
        self.proc = subprocess.Popen(server_command(executable, *args), stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                     stderr=subprocess.PIPE)
        self.inbox = queue.Queue()
        self.reader = threading.Thread(target=self.read, daemon=True)
        self.reader.start()
        self.next_id = 1

    def read(self):
        try:
            stream = self.proc.stdout
            while True:
                first = stream.readline()
                if not first:
                    return
                assert first.startswith(b'Content-Length: '), first
                length = int(first.split(b':', 1)[1])
                while True:
                    line = stream.readline()
                    assert line and line.endswith(b'\r\n'), line
                    if line == b'\r\n':
                        break
                payload = stream.read(length)
                assert len(payload) == length
                self.inbox.put(json.loads(payload))
        except BaseException as e:
            self.inbox.put(e)

    def raw(self, payload):
        self.proc.stdin.write(f'Content-Length: {len(payload)}\r\n\r\n'.encode() + payload)
        self.proc.stdin.flush()

    def send(self, message):
        self.raw(json.dumps({'jsonrpc': '2.0', **message}, ensure_ascii=False).encode())

    def receive(self):
        message = self.inbox.get(timeout=5)
        if isinstance(message, BaseException):
            raise message
        return message

    def request(self, method, params=None):
        i = self.next_id
        self.next_id += 1
        self.send({'id': i, 'method': method, **({'params': params} if params is not None else {})})
        response = self.receive()
        assert response.get('id') == i, response
        return response

    def notify(self, method, params=None):
        self.send({'method': method, **({'params': params} if params is not None else {})})

    def diagnostics(self, uri, version=None):
        msg = self.receive()
        assert msg.get('method') == 'textDocument/publishDiagnostics', msg
        p = msg['params']
        assert p['uri'] == uri and p.get('version') == version, p
        return p['diagnostics']

    def close(self):
        if self.proc.poll() is None:
            self.proc.kill()
        self.proc.wait(timeout=5)
        self.reader.join(timeout=2)
        self.proc.stdin.close()
        self.proc.stdout.close()
        self.proc.stderr.close()


def utf16(s):
    return len(s.encode('utf-16-le')) // 2


def decode_tokens(data, text, legend):
    assert len(data) % 5 == 0
    line = col = 0
    end_line = end_col = 0
    tokens = []
    lines = text.splitlines()
    for i in range(0, len(data), 5):
        delta_line, delta_col, length, kind, mods = data[i:i+5]
        line += delta_line
        col = delta_col if delta_line else col + delta_col
        assert (line, col) >= (end_line, end_col) and length > 0
        assert line < len(lines) and col + length <= utf16(lines[line])
        assert 0 <= kind < len(legend) and mods == 0
        spelling = lines[line].encode('utf-16-le')[2*col:2*(col+length)].decode('utf-16-le')
        tokens.append((line, col, spelling, legend[kind]))
        end_line, end_col = line, col + length
    return tokens


def initialize(c):
    response = c.request('initialize', {'processId': None, 'rootUri': None, 'capabilities': {}})
    cap = response['result']['capabilities']
    c.notify('initialized', {})
    return cap


def shutdown(c):
    assert c.request('shutdown')['result'] is None
    c.notify('exit')
    assert c.proc.wait(timeout=5) == 0, c.proc.stderr.read()
    c.reader.join(timeout=3)
    assert not c.reader.is_alive() and c.inbox.empty()
