"""Exercise the executable using real LSP/JSON-RPC messages over pipes."""
import json
import queue
import subprocess
import sys
import threading


class Client:
    def __init__(self, executable, *args):
        self.proc = subprocess.Popen([executable, *args], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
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


def test(executable):
    c = Client(executable)
    try:
        c.raw(b'{ broken')
        assert c.receive()['error']['code'] == -32700
        c.raw(b'42')
        assert c.receive()['error']['code'] == -32600
        response = c.request('initialize', {'processId': None, 'rootUri': None, 'capabilities': {}})
        cap = response['result']['capabilities']
        assert cap['positionEncoding'] == 'utf-16'
        assert cap['textDocumentSync'] == {'openClose': True, 'change': 1}
        sem = cap['semanticTokensProvider']
        assert sem['full'] is True and not sem.get('range')
        c.notify('initialized', {})
        assert c.request('not/lbx')['error']['code'] == -32601
        assert c.request('textDocument/semanticTokens/full', {})['error']['code'] == -32602
        c.notify('textDocument/didOpen', {})  # malformed notification, ignored safely
        uri = 'file:///path%20with%20spaces/example.lbx'
        valid = 'int n=2;\r\nreturn <Card title="é😀">one\r\ntwo</Card>;'
        invalid = valid.replace('</Card>', '</Other>')
        c.notify('textDocument/didOpen', {'textDocument': {'uri': uri, 'languageId': 'lbx',
                                                          'version': 1, 'text': valid}})
        assert not c.diagnostics(uri, 1)
        doc = {'textDocument': {'uri': uri}}
        tokens = decode_tokens(c.request('textDocument/semanticTokens/full', doc)['result']['data'], valid,
                               sem['legend']['tokenTypes'])
        assert (1, 8, 'Card', 'type') in tokens, tokens
        assert (1, 13, 'title', 'property') in tokens, tokens
        assert (1, 19, '"é😀"', 'string') in tokens, tokens
        assert (2, 0, 'two', 'string') in tokens, tokens
        assert all(t[0] != 0 for t in tokens), tokens

        def edit(version, text):
            c.notify('textDocument/didChange', {'textDocument': {'uri': uri, 'version': version},
                                               'contentChanges': [{'text': text}]})

        edit(2, invalid)
        diag = c.diagnostics(uri, 2)
        assert diag and diag[0]['severity'] == 1 and diag[0]['code'] == 'LBX1002', diag
        assert diag[0]['range'] == {'start': {'line': 2, 'character': 3},
                                    'end': {'line': 2, 'character': 11}}, diag
        assert diag[0]['relatedInformation'][0]['location']['uri'] == uri, diag
        # Request tokens from the partial/recovered tree; result must be safe.
        decode_tokens(c.request('textDocument/semanticTokens/full', doc)['result']['data'], invalid,
                      sem['legend']['tokenTypes'])
        edit(3, valid)
        assert not c.diagnostics(uri, 3)
        edit(2, invalid)  # superseded snapshot must not publish after v3
        assert c.request('textDocument/semanticTokens/full', doc)['result']['data']
        edit(4, 'return <A title="é😀">x</B>;')
        diag = c.diagnostics(uri, 4)[0]
        assert diag['code'] == 'LBX1002' and diag['range']['start']['line'] == 0, diag
        # A wrong closing name follows non-BMP text on the same line.
        start = utf16('return <A title="é😀">x')
        assert diag['range'] == {'start': {'line': 0, 'character': start},
                                 'end': {'line': 0, 'character': start + 4}}, diag
        edit(5, valid)
        assert not c.diagnostics(uri, 5)
        c.notify('textDocument/didClose', doc)
        assert not c.diagnostics(uri)
        assert c.request('textDocument/semanticTokens/full', doc)['result'] is None
        assert c.request('shutdown')['result'] is None
        assert c.request('textDocument/semanticTokens/full', doc)['error']
        c.notify('exit')
        assert c.proc.wait(timeout=5) == 0, c.proc.stderr.read()
        c.reader.join(timeout=3)
        assert not c.reader.is_alive() and c.inbox.empty()
    finally:
        c.close()

    # The explicitly selected Ladybyte profile accepts the compatibility syntax
    # that the default core profile rejects. Exercise real CLI selection.
    for args, accepted in [((), False), (("--profile", "ladybyte"), True)]:
        c = Client(executable, *args)
        try:
            assert c.request('initialize', {'processId': None, 'rootUri': None,
                                            'capabilities': {}})['result']
            c.notify('initialized', {})
            uri = 'untitled:Profile.lbx'
            c.notify('textDocument/didOpen', {'textDocument': {'uri': uri, 'languageId': 'lbx',
                      'version': 1, 'text': 'return <A props={p} key={1}/>;'}})
            assert (not c.diagnostics(uri, 1)) == accepted
            assert c.request('shutdown')['result'] is None
            c.notify('exit')
            assert c.proc.wait(timeout=5) == 0
        finally:
            c.close()

    # Unclean exit and EOF in the middle of a frame terminate, never hang.
    for raw in [b'Content-Length: 80\r\n\r\n{', b'Content-Length: 1\r\n',
                b'Content-Length: 33\r\n\r\n{"jsonrpc":"2.0","method":"exit"}']:
        p = subprocess.run([executable], input=raw, capture_output=True, timeout=5)
        assert p.returncode != 0, p


if __name__ == '__main__':
    test(sys.argv[1])
