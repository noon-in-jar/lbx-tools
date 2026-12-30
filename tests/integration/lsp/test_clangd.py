"""Exercise the native and WebAssembly servers against their respective clangd builds."""
from client import Client, decode_tokens
from pathlib import Path
import json
import sys
import tempfile
import time


class ClangdClient(Client):
    def __init__(self, executable, clangd, profile):
        args = [] if executable.endswith('.cjs') else ['--clangd', clangd]
        super().__init__(executable, *args, '--profile', profile)
        self.notifications = []

    def request(self, method, params=None):
        i = self.next_id
        self.next_id += 1
        self.send({'id': i, 'method': method, **({'params': params} if params is not None else {})})
        while True:
            reply = self.receive()
            if reply.get('id') == i:
                assert 'error' not in reply, reply
                return reply['result']
            self.notifications.append(reply)

    def wait_diagnostics(self, uri, version, predicate):
        deadline = time.monotonic() + 15
        while time.monotonic() < deadline:
            if not self.notifications:
                self.notifications.append(self.receive())
            reply = self.notifications.pop(0)
            if reply.get('method') != 'textDocument/publishDiagnostics':
                continue
            p = reply['params']
            if p['uri'] == uri and p.get('version') == version and predicate(p['diagnostics']):
                return p['diagnostics']
        raise AssertionError('No matching diagnostics')


def test(executable, clangd, profile):
    with tempfile.TemporaryDirectory(prefix='lbx clangd ') as temp:
        root = Path(temp)
        build = root / 'build'
        gen = build / 'lbx' / 'app' / '0123456789abcdef'
        gen.mkdir(parents=True)
        header = root / 'header.lbxh'
        source = root / 'main.lbx'
        shadow = gen / 'main.lbx.cc'
        generated_header = gen / 'header.lbxh'
        # Real compile flags and a generated header, not the original raw markup,
        # must be used. The C++ source on disk is deliberately unrelated.
        original_header = 'inline int from_header(){return 1;}\n'
        header.write_text(original_header, encoding='utf-8')
        source.write_text('int disk_only;\n', encoding='utf-8')
        shadow.write_text('int disk_only;\n', encoding='utf-8')
        generated_header.write_text(original_header, encoding='utf-8')
        (build / 'compile_commands.json').write_text(json.dumps([{
            'directory': str(build), 'file': str(shadow),
            'arguments': ['clang++','-std=c++23','-DPROJECT_NUMBER=7','-I'+str(gen),'-c',str(shadow)]
        }]), encoding='utf-8')
        c = ClangdClient(executable, clangd, profile)
        try:
            cap = c.request('initialize', {'processId': None, 'rootUri': root.as_uri(), 'capabilities': {}})['capabilities']
            assert cap['hoverProvider'] and cap['definitionProvider'] and cap['referencesProvider'], cap
            c.notify('initialized', {})
            uri, huri = source.as_uri(), header.as_uri()
            doc = {'textDocument': {'uri': uri}}
            hdoc = {'textDocument': {'uri': huri}}
            def open_doc(uri, text):
                c.notify('textDocument/didOpen', {'textDocument': {'uri': uri,'languageId':'lbx','version':1,'text':text}})
            def edit(version, text):
                c.notify('textDocument/didChange', {'textDocument': {'uri':uri,'version':version}, 'contentChanges':[{'text':text}]})
            open_doc(huri, original_header)
            c.wait_diagnostics(huri, 1, lambda d: not d)
            c.wait_diagnostics(huri, 1, lambda d: not d) # clangd, not LBX's initial publication
            valid = '#include "header.lbxh"\nstruct CardProps {int value;};\nint Card(CardProps props){return props.value;}\nint fn(){\n  int number = PROJECT_NUMBER;\n  auto card = <Card value={number}/>;\n  return card + from_header();\n}\n'
            broken = valid.replace('from_header();','missing_name;')
            open_doc(uri, broken)
            errors = c.wait_diagnostics(uri,1,lambda d:any('missing_name' in x['message'] for x in d))
            assert len(errors)==1 and errors[0]['source']=='clangd',errors
            assert errors[0]['range']['start']=={'line':6,'character':16},errors
            edit(2,valid)
            c.wait_diagnostics(uri,2,lambda d:not d)
            c.wait_diagnostics(uri,2,lambda d:not d) # confirms actual compile flags/header worked
            result=c.request('textDocument/semanticTokens/full',doc)
            tokens=decode_tokens(result['data'],valid,cap['semanticTokensProvider']['legend']['tokenTypes'])
            assert any(t[:3]==(4,6,'number') for t in tokens),tokens
            assert (5,15,'Card','type') in tokens,tokens
            assert any(t[:3]==(5,27,'number') for t in tokens),tokens
            def pos(line,col,doc=doc):return {**doc,'position':{'line':line,'character':col}}
            hovered=c.request('textDocument/hover',pos(4,7))
            assert hovered and 'number' in json.dumps(hovered),hovered
            refs=c.request('textDocument/references',{**pos(4,7),'context':{'includeDeclaration':True}})
            assert refs and all(r['uri']==uri for r in refs),refs
            definition=c.request('textDocument/definition',pos(6,18))
            assert definition and definition[0]['uri']==huri,definition
            ht=c.request('textDocument/semanticTokens/full',hdoc)
            assert ht['data'],ht
            c.notify('textDocument/didChange', {'textDocument':{'uri':huri,'version':2},
                'contentChanges':[{'text':'inline int from_header(){return unknown_header_value;}\n'}]})
            hd=c.wait_diagnostics(huri,2,lambda d:any('unknown_header_value' in x['message'] for x in d))
            assert hd[0]['source']=='clangd' and hd[0]['range']['start']=={'line':0,'character':32},hd
            c.notify('textDocument/didChange', {'textDocument':{'uri':huri,'version':3}, 'contentChanges':[{'text':original_header}]})
            c.wait_diagnostics(huri,3,lambda d:not d)
            # Completion at a partial identifier need not be valid C++; LBX
            # itself is still structurally valid and clangd can offer results.
            partial=valid.replace('from_header();','from_')
            edit(3,partial)
            completion=c.request('textDocument/completion',pos(6,21))
            items=completion if isinstance(completion,list) else completion['items']
            assert any('from_header' in it['label'] for it in items),items
            edit(4,valid.replace('/>','></Wrong>'))
            errors=c.wait_diagnostics(uri,4,lambda d:any(x.get('source')=='lbx' for x in d))
            assert all(x.get('source')=='lbx' for x in errors),errors
            assert c.request('textDocument/hover',pos(4,7)) is None
            edit(5,valid)
            c.wait_diagnostics(uri,5,lambda d:not d)
            assert c.request('textDocument/hover',pos(4,7))
            c.notify('textDocument/didClose',doc)
            c.wait_diagnostics(uri,None,lambda d:not d)
            c.notify('textDocument/didClose',hdoc)
            c.wait_diagnostics(huri,None,lambda d:not d)
            assert c.request('shutdown') is None
            c.notify('exit')
            assert c.proc.wait(timeout=5)==0,c.proc.stderr.read()
            # IDE analysis never modifies original or generated files.
            assert source.read_text()=='int disk_only;\n' and shadow.read_text()=='int disk_only;\n'
        finally:
            if c.proc.poll() is not None and c.proc.returncode:
                print(c.proc.stderr.read().decode(errors='replace'),file=sys.stderr)
            c.close()


def test_nested_project(executable, clangd, profile, copied):
    """Nested Ninja build, with or without a CMake Tools DB copy."""
    with tempfile.TemporaryDirectory(prefix='lbx nested ') as tmp:
        root = Path(tmp)
        build = root / 'build' / 'dev'
        gen = build / 'lbx' / 'ExampleApp' / '0123456789abcdef'
        source = root / 'src' / 'Main.lbx'
        header = root / 'src' / 'components' / 'Widget.lbxh'
        shadow = gen / 'src' / 'Main.lbx.cc'
        generated_header = gen / 'src' / 'components' / 'Widget.lbxh'
        header.parent.mkdir(parents=True)
        generated_header.parent.mkdir(parents=True)
        native_include = root / 'native-include'
        native_include.mkdir()
        (native_include / 'config.h').write_text('inline int configured_value = 3;\n')
        native_header = '#include <config.h>\n'
        (source.parent/'Native.h').write_text(native_header)
        (shadow.parent/'Native.h').write_text(native_header)
        raw = 'inline int HeaderFactory(){return 1;}\ninline int from_header(){return <HeaderFactory/>;}\n'
        header.write_text(raw)
        generated_header.write_text(raw.replace('<HeaderFactory/>','HeaderFactory()'))
        code = '#include "Native.h"\n#include "components/Widget.lbxh"\nint result(){return PROJECT_NUMBER + from_header() + configured_value;}\n'
        source.write_text(code)
        shadow.write_text(code)
        (build/'CMakeCache.txt').write_text('CMAKE_HOME_DIRECTORY:INTERNAL=' + str(root) + '\n')
        db = json.dumps([{'directory':str(build), 'file':str(shadow), 'arguments':[
            'clang++', '-std=c++23', '-DPROJECT_NUMBER=7', '-I'+str(native_include), '-I'+str(gen), '-c', str(shadow)]}])
        (build/'compile_commands.json').write_text(db)
        if copied:
            (root/'compile_commands.json').write_text(db)
        c = ClangdClient(executable, clangd, profile)
        try:
            c.request('initialize', {'processId':None, 'rootUri':root.as_uri(), 'capabilities':{}})
            c.notify('initialized', {})
            c.notify('textDocument/didOpen', {'textDocument':{'uri':source.as_uri(),'languageId':'lbx','version':1,'text':code}})
            c.wait_diagnostics(source.as_uri(), 1, lambda d:not d)
            # The next publication must be clangd and must contain no errors:
            # fallback sibling C++ sees raw Widget.lbxh and misses config.h.
            result = c.wait_diagnostics(source.as_uri(), 1, lambda d:True)
            assert not result, result
            c.notify('textDocument/didOpen', {'textDocument':{'uri':header.as_uri(),'languageId':'lbx','version':1,'text':raw}})
            c.wait_diagnostics(header.as_uri(), 1, lambda d:not d)
            result = c.wait_diagnostics(header.as_uri(), 1, lambda d:True)
            assert not result, result
            c.request('shutdown'); c.notify('exit')
            assert c.proc.wait(timeout=5) == 0
        finally:
            c.close()


if __name__=='__main__':
    test(sys.argv[1],sys.argv[2],sys.argv[3])
    test_nested_project(sys.argv[1], sys.argv[2], sys.argv[3], False)
    test_nested_project(sys.argv[1], sys.argv[2], sys.argv[3], True)
