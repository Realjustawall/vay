import json,subprocess as sp,sys,statistics,time,tempfile
from pathlib import Path
root=Path(sys.argv[1])
tools={'stable':root/'baseline/vay.exe','phase1':root/'vay.exe','phase2':root/'phase2/vay.exe'}
samples={k:[] for k in tools}
with tempfile.TemporaryDirectory() as d:
 for i in range(6):
  for key in list(tools)[i%3:]+list(tools)[:i%3]:
   dest=Path(d)/f'{key}-{i}.exe'
   args=['build'] if key=='stable' else ['build-native']
   args+=['examples/calculator.vay',dest]
   if key!='stable':args.append('windows-x64')
   start=time.perf_counter()
   sp.run([tools[key],*args],check=True,capture_output=True,timeout=60)
   ms=round((time.perf_counter()-start)*1000,2)
   trace=sp.check_output([dest,'--smoke'],timeout=15)
   if not i and key=='stable':baseline=trace
   assert trace==baseline
   samples[key].append(ms)
for k,v in samples.items():print(k,v[0],statistics.median(v[1:]))
(root/'phase2/bench.json').write_text(json.dumps(samples,indent=2))

