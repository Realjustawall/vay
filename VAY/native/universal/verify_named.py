"""Compare named forms with equivalent legacy programs. Run from VAY/."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile

compiler = Path(sys.argv[1]).resolve()

def call(*args, expected=0):
    p = subprocess.run([compiler, *args], capture_output=True, timeout=45)
    if p.returncode != expected:
        raise RuntimeError((args, p.returncode, p.stderr))
    return p.stdout

with tempfile.TemporaryDirectory() as folder:
    root = Path(folder)
    source = root / 'source.vay'
    sample = Path('native/universal/named.vay')
    data = json.loads(call('analyze', sample))
    assert [s['name'] for s in data['slots']] == ['price', 'qty', 'total']
    event = data['rows'][4]
    assert event['operands'] == [0, 1] and event['slot'] == 2 and event['operator'] == '*'
    assert sample.read_bytes()[event['byte']:].startswith(b'On{')

    for case, (a, b) in enumerate([(15, 3), (-20, 0), (2147483647, 2147483647)]):
        named = f'@A.Input{{unit_1={a}}}Input{{b={b}}}Let{{out=0}}Show{{out}}'
        legacy = f'@A.I{{{a}}}I{{{b}}}N{{0}}V{{2}}'
        for index, op in enumerate('+-*/'):
            named += 'On{"apply",out=unit_1' + op + 'b}'
            legacy += 'C{0,1,2,' + str(index) + '}'
        named += 'B{b,3,0}C{unit_1,1,out,0}'
        legacy += 'B{1,3,0}C{0,1,2,0}'
        traces = []
        for i, program in enumerate([legacy, named, named]):
            source.write_text(program, encoding='utf8')
            dest = root / f'case{case}-{i}.exe'
            if i == 1:
                call('build', source, dest)
            else:
                call('build-native', source, dest, 'windows-x64')
            traces.append(subprocess.check_output([dest, '--smoke'], timeout=5))
        assert traces[0] and traces[0] == traces[1] == traces[2], traces

    for invalid in ['Input{a=1}Let{a=2}', 'Show{missing}', 'Let{1a=0}',
                    'Let{x=2147483648}', 'Let{x=-2147483648}', 'Let{x=}',
                    'Let{x=0}On{"x",x=x%0}', 'Let{x=1}On{"x",x=x+missing}',
                    'Let{x=1}On{"x",x=x+x+x}', 'Let{'+'s'*65+'=1}']:
        source.write_text('@A.'+invalid, encoding='utf8')
        assert json.loads(call('diagnose', source, expected=1))['phase'] == 'parse'
        dest = root / 'reject.exe'
        call('build-native', source, dest, 'windows-x64', expected=1)
        assert not dest.exists()
    source.write_bytes('@A.T{"\u20ac"}\nShow{unknown}'.encode())
    error = json.loads(call('diagnose', source, expected=1))
    assert (error['line'], error['column']) == (2, 6)
    call('build-native', sample, root / 'jni.c', 'android-jni-source')
    print('Named forms: 3 differential scenarios, 10 rejected programs, diagnostics, JSON and JNI generation passed.')
