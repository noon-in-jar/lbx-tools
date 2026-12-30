from client import Client, initialize, shutdown, utf16, decode_tokens
import sys


def test(executable):
    c = Client(executable, "--no-clangd")
    try:
        sem = initialize(c)['semanticTokensProvider']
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
        # Duplicate open and ranged changes must not replace the current snapshot.
        c.notify('textDocument/didOpen', {'textDocument': {'uri': uri, 'languageId': 'lbx', 'version': 4, 'text': invalid}})
        c.notify('textDocument/didChange', {'textDocument': {'uri': uri, 'version': 4},
                 'contentChanges': [{'range': {'start': {'line': 0, 'character': 0}, 'end': {'line': 0, 'character': 0}}, 'text': invalid}]})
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
        shutdown(c)
    finally:
        c.close()


if __name__ == '__main__':
    test(sys.argv[1])
