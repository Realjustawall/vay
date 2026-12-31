"""Deterministic Win64 surface checks. No dashboard fixtures."""
import json,random,subprocess,sys,tempfile
from pathlib import Path
tool=Path(sys.argv[1]).resolve()
here=Path(__file__).resolve().parent
def run(*args,code=0):
    p=subprocess.run(args,capture_output=True,timeout=40)
    if p.returncode!=code:raise RuntimeError((args,p.returncode,p.stdout,p.stderr))
    return p.stdout
prefix='@A.Cn{}Ui{"surface","app","Test","s"}Ui{"theme","t","-","paper=#010101;accent=#445566;ink=#ffffff"}Ui{"style","s","paper","ink;14;5;2;3"}'
stack='Ui{"stack","x","","s"}'
leaf='Ui{"label","leaf","A","s"}'
with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)
    path=root/'test.vay'
    for text in [stack,leaf+leaf,'Ge{}',stack*25+leaf+'Ge{}'*25,
                 'Ui{"button","b","Open;open:o","s"}','Ui{"button","b","Exit;run","s"}',
                 'Ui{"define","f","0","s"}Ui{"use","nested","","f;-"}Ge{}',
                 'Ui{"theme","c","t","other=#001122"}'+leaf,
                 'Ui{"grid","root","0","s"}Ge{}','Ui{"label","wrong","x","missing"}']:
        path.write_text(prefix+text)
        if json.loads(run(tool,'diagnose',path,code=1))['ok']:raise RuntimeError(text)
    rng=random.Random(3701)
    for i in range(12):
        depth=rng.randint(1,19)
        body=stack*depth+'Ui{"grid","g","120","s"}'+''.join(leaf.replace('leaf','leaf'+str(j)) for j in range(rng.randint(1,15)))+'Ge{}'*(1+depth)
        path.write_text(prefix+body)
        run(tool,'check',path)
        if i<3:
            exe=root/f'tree{i}.exe'
            run(tool,'build',path,exe)
            run(exe,'--smoke')
    for name in ['practice','review','stock']:
        src=here.parents[1]/'examples'/'surfaces'/(name+'.vay')
        exe=root/(name+'.exe')
        run(tool,'build',src,exe)
        run(exe,'--smoke','--data',src.with_suffix('.txt'))
        for invalid in [b'x=y\nx=z',b'\x00',b'x='+b'a'*513,b'\xff',b'a'*65537]:
            data=root/'invalid.txt'
            data.write_bytes(invalid)
            run(exe,'--smoke','--data',data,code=12)
        result=run(sys.executable,here/'verify_surface_window.py',exe)
        print(result.decode())
print('Surface suite passed')
