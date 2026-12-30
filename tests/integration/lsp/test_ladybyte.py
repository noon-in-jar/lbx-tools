import sys

from client import Client, decode_tokens, initialize, shutdown


def test(executable):
    c = Client(executable, '--no-clangd', '--profile', 'ladybyte')
    try:
        legend = initialize(c)['semanticTokensProvider']['legend']['tokenTypes']
        uri = 'file:///view.lbxh'
        invalid = 'return <Details><P/><Summary>Late</Summary></Details>;'
        c.notify('textDocument/didOpen', {'textDocument': {
            'uri': uri, 'languageId': 'lbx', 'version': 1, 'text': invalid}})
        errors = c.diagnostics(uri, 1)
        assert len(errors) == 1 and errors[0]['code'] == 'LBX1004', errors
        assert errors[0]['range']['start']['character'] == invalid.index('<Summary>'), errors

        valid = """context.setHead(<Head><Title>Demo</Title><Meta name="description" content="Hello"/></Head>);
return <Window><Body>
  <Style>P { color: red; }</Style>
  <Details><Summary>Title</Summary><P>Hello <Strong>world</Strong></P></Details>
  <P><A href="word"><Ruby>漢<Rt>かん</Rt></Ruby></A></P>
  <Ul><Li>First</Li></Ul>
  <Form><Fieldset><Legend>Upload</Legend><FileInput name="file"/></Fieldset></Form>
  <Table><Tr><Th scope="col">Name</Th><Td>Value</Td></Tr></Table>
  <Popover bind:open={shown}><Label>Content</Label></Popover>
  <TextInput><Datalist><Option value="Berlin"/></Datalist></TextInput>
  <Select><Option value="de">German</Option></Select>
  <Picture src="fallback.png"><Source srcset="wide.png 2x"/></Picture>
</Body></Window>;"""
        c.notify('textDocument/didChange', {'textDocument': {'uri': uri, 'version': 2},
                                           'contentChanges': [{'text': valid}]})
        assert not c.diagnostics(uri, 2)
        doc = {'textDocument': {'uri': uri}}
        data = c.request('textDocument/semanticTokens/full', doc)['result']['data']
        tokens = decode_tokens(data, valid, legend)
        assert (2, 9, 'P { color: red; }', 'string') in tokens, tokens
        for tag in ('Head', 'Meta', 'Window', 'Body', 'Summary', 'Strong', 'A', 'Ruby', 'Rt', 'Li', 'Fieldset',
                    'FileInput', 'Th', 'Td', 'Popover', 'Datalist', 'Option', 'Source'):
            assert any(t[2:] == (tag, 'type') for t in tokens), tokens
        assert any(t[2:] == ('srcset', 'property') for t in tokens), tokens
        # Exercise contextual constraints through tolerant parsing on successive edits.
        for version, markup in enumerate((
            '<Window><Body/><Body/></Window>',
            '<Ul><Label>Invalid</Label></Ul>',
            '<Form><Panel><Form/></Panel></Form>',
            '<Panel><Option>Invalid</Option></Panel>',
            '<Table><Tr><Td colspan="0"/></Tr></Table>',
            '<Picture><Source/></Picture>',
        ), start=3):
            c.notify('textDocument/didChange', {'textDocument': {'uri': uri, 'version': version},
                                               'contentChanges': [{'text': f'return {markup};'}]})
            errors = c.diagnostics(uri, version)
            assert errors and errors[0]['code'] == 'LBX1004', (markup, errors)
        shutdown(c)
    finally:
        c.close()


if __name__ == '__main__':
    test(sys.argv[1])
