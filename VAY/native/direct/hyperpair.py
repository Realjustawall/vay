"""Interleaved baseline and candidate comparison after hyperbench.py."""
import json,statistics,sys,time,hashlib,subprocess
from pathlib import Path
root=Path(sys.argv[1])
tags=['base',sys.argv[2]]
samples=[]
for name in ['format','fields','form','mixed']:
    for round_id in range(10):
        for tag in (tags if round_id%2==0 else tags[::-1]):
            cmd=[root/tag/(name+'.exe')]
            if name!='format':cmd.append('--smoke')
            start=time.perf_counter_ns()
            b=subprocess.run(cmd,capture_output=True,check=True,timeout=30).stdout
            ms=(time.perf_counter_ns()-start)/1e6
            if name=='format':
                value=float(b.split()[0])
                digest=b.split()[1].decode()
            else:
                value=ms
                digest=hashlib.sha256(b'\n'.join(s for s in b.splitlines() if b'paints' not in s)).hexdigest()
            samples.append(dict(case=name,round=round_id,tag=tag,ms=value,digest=digest))
    if len({s['digest'] for s in samples if s['case']==name})!=1:raise RuntimeError(name)
    for tag in tags:
        data=[s['ms'] for s in samples if s['case']==name and s['tag']==tag and s['round']]
        print(name,tag,'median,min,max',*[round(x,3) for x in [statistics.median(data),min(data),max(data)]])
(root/'paired.json').write_text(json.dumps(samples,indent=2))
