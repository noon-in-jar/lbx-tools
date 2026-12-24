from client import Client, initialize, shutdown
import sys


def test(executable):
    c = Client(executable, "--no-clangd")
    try:
        cap = initialize(c)
        assert cap['positionEncoding'] == 'utf-16'
        assert cap['textDocumentSync'] == {'openClose': True, 'change': 1}
        sem = cap['semanticTokensProvider']
        assert sem['full'] is True and not sem.get('range')
        assert sem['legend']['tokenTypes'] == ['type', 'property', 'string', 'comment', 'operator', 'keyword']
        assert c.request('shutdown')['result'] is None
        assert c.request('textDocument/semanticTokens/full', {'textDocument': {'uri': 'untitled:test'}})['error']
        c.notify('exit')
        assert c.proc.wait(timeout=5) == 0, c.proc.stderr.read()
        c.reader.join(timeout=3)
        assert not c.reader.is_alive() and c.inbox.empty()
    finally:
        c.close()

    # The explicitly selected Ladybyte profile accepts the compatibility syntax
    # that the default core profile rejects. Exercise real CLI selection.
    for args, accepted in [((), False), (("--profile", "ladybyte"), True)]:
        c = Client(executable, "--no-clangd", *args)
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


if __name__ == '__main__':
    test(sys.argv[1])
