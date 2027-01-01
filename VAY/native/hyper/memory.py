"""Test plans with overlapping lifetimes and explicit asynchronous completion fences."""
import json,random,subprocess,sys,tempfile
from pathlib import Path
rng=random.Random(247)
with tempfile.TemporaryDirectory() as d:
    path=Path(d)/'intervals.txt'
    def plan(data,fail=False):
        path.write_text(data)
        p=subprocess.run([sys.argv[1],'plan-memory',path],capture_output=True,timeout=5)
        assert p.returncode==int(fail),p.stderr
        if not fail:return json.loads(p.stdout)
    for bad in ['0 0','1 3 0 1 2','1 1 1 1 4','1 1 -1 2 1','1 1 1 3','1 1 1 2 0','1 1 0 3 18446744073709551615']:
        plan(bad,True)
    example=plan('512 256\n0 4 256\n0 2 244\n2 4 64\n4 5 512')
    assert example['arena']==example['livePeak']==512 and example['fits']
    checks=0
    for case in range(160):
        a=2**rng.randrange(13)
        blocks=[(rng.randrange(20),rng.randrange(1,9),rng.randrange(1,12000)) for _ in range(60)]
        out=plan(f'65536 {a}\n'+''.join(f'{x} {x+y} {z}\n' for x,y,z in blocks))
        assert len(out['offsets'])==len(blocks)
        assert out['fits']==(out['arena']<=65536)
        peak=0
        for t in range(28):
            live=sorted((offset,offset+((z+a-1)//a)*a) for offset,(x,y,z) in zip(out['offsets'],blocks) if x<=t<x+y)
            assert all(u%a==0 and v<=out['arena'] for u,v in live)
            assert all(v<=w for (_,v),(w,_) in zip(live,live[1:]))
            peak=max(peak,sum(v-u for u,v in live));checks+=1
        assert peak==out['livePeak']<=out['arena']<=out['sum']
print(json.dumps(dict(synthetic=example,steps=checks)))
