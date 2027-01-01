"""Verify the debug process against source-mapped event expectations."""
from pathlib import Path
import json, subprocess, sys, tempfile
compiler=Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as d:
    root=Path(d)
    for ext,cmd in [('vay',None),('vnt','tokens'),('vnb','pack')]:
        src=root/'source.vay'
        src.write_bytes(b'@A.Input{a=12,"A"}Input{b=3,"B"}Let{x=0}Show{x,"Result"}On{"Divide",x=a/b}')
        program=src.with_suffix('.'+ext)
        if cmd:
            subprocess.run([compiler,cmd,src,program],check=True,timeout=20)
        rows=json.loads(subprocess.check_output([compiler,'analyze',program]))['rows']
        dest=root/(ext+'.exe')
        subprocess.run([compiler,'build-debug',program,dest],check=True,timeout=40)
        trace=subprocess.check_output([dest],input=b'3 0\n1 0\n3 0\n0 nan\nbad\nreset\nwatch\nquit\n',timeout=10)
        events=list(map(json.loads,trace.splitlines()))
        assert [e['status'] for e in events]==[0,0,0,4,2,6,0,0],events
        assert events[1]['byte']==rows[3]['byte']
        assert events[1]['slots']==[12,3,4]
        assert all(e['slots']==[12,0,4] for e in events[2:6])
        assert events[0]==events[-1]==events[-2]
print('Debug host passed for text, VNT1 and VNB1')
