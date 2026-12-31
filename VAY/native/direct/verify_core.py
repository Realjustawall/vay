"""Win64 differential gate. Supply a frozen baseline to also collect raw build times."""
import json, os, platform, statistics, subprocess, sys, tempfile, time
from pathlib import Path
tool=Path(sys.argv[1]).resolve()
baseline=Path(sys.argv[2]).resolve() if len(sys.argv)>2 else None
def run(*args,code=0):
    p=subprocess.run(args,capture_output=True,timeout=40)
    if p.returncode!=code:
        raise RuntimeError((args,p.returncode,p.stdout,p.stderr))
    return p.stdout
def verify(ok,context):
    if not ok: raise RuntimeError(context)
samples=[]
with tempfile.TemporaryDirectory(prefix="vay core ") as root:
    root=Path(root)
    src=root/"code.vay"
    def build(name,compiler,mode):
        output=root/(name+".exe")
        t=time.perf_counter_ns()
        run(compiler,mode,src,output)
        ms=(time.perf_counter_ns()-t)/1e6
        result=run(output,"--smoke")
        return result,ms,output.stat().st_size
    for i,text in enumerate(['@A.\nV{9}','@A.N{1}C{0,0,0,4}','@A.T{"x}', '@A.'+'N{0}'*257,'@A.N{2147483648}']):
        src.write_text(text,encoding="utf8")
        d=json.loads(run(tool,'diagnose',src,code=1))
        verify(not d['ok'] and (i or d['line']==2),d)
        run(tool,'build',src,root/'bad.exe',code=1)
        verify(not (root/'bad.exe').exists(),'failed build published')
    for i,text in enumerate([
        'N{7}N{2}N{0}'+''.join('C{0,1,2,%d}'%j for j in range(4)),
        'Nm{3,1,2,5}N{9}B{0,1,0}Nm{7,3,2,0}B{0,-7,1}',
        'N{0}N{1}C{1,0,0,3}C{1,1,1,0}',
        'N{2147483647}C{0,0,0,2}',
        'T{"سلام"}Tx{"سلام"}Tx{".text\\n.byte 0"}',
        'Nm{1,1,1,0}'*256,
        'N{-2147483647}N{3}C{0,1,0,3}',
    ]):
        src.write_text('@A.'+text,encoding='utf8')
        meta=json.loads(run(tool,'diagnose',src))
        verify(meta['ok'] and meta['rows'][0]>=3,meta)
        result=build('asm'+str(i),tool,'build')[0]
        verify(result==build('ref'+str(i),tool,'build-c')[0],(i,result))
        if baseline:verify(result==build('old'+str(i),baseline,'build')[0],(i,result))
        if i==0:verify([r.split()[1] for r in result.splitlines()]==[b'9',b'5',b'14',b'3.5'],result)
        if i==3:verify(b'exceeds' in result,result)
    dest=root/'existing.exe'
    dest.write_bytes(b'preserve')
    run(tool,'build',src,dest,code=1)
    verify(dest.read_bytes()==b'preserve','destination changed')
    print('Differential gate passed')
    if baseline:
        for case in ('hello','counter','calculator'):
            src=Path(__file__).resolve().parents[2]/'examples'/(case+'.vay')
            for i in range(7):
                pair=[baseline,tool]
                if i%2:pair.reverse()
                outputs=[]
                for compiler in pair:
                    label='baseline' if compiler==baseline else 'asm'
                    out,ms,size=build(case+label+str(i),compiler,'build')
                    outputs.append(out)
                    samples.append(dict(case=case,backend=label,iteration=i,ms=ms,bytes=size))
                verify(outputs[0]==outputs[1],case)
            for name in ('baseline','asm'):
                rows=[s for s in samples if s['case']==case and s['backend']==name]
                print(case,name,round(statistics.median(r['ms'] for r in rows),2),rows[0]['bytes'])
        print(json.dumps(dict(os=platform.platform(),cpu=platform.processor(),gcc=run('gcc','-dumpfullversion').decode().strip(),samples=samples)))
