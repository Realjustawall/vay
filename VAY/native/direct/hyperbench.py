"""Windows benchmark. First run baseline, then candidate. Use an empty work directory."""
import json,os,sys,subprocess,platform,hashlib,statistics,random,time,shutil
from pathlib import Path
import psutil
def run(*args):
    return subprocess.run(args,capture_output=True,timeout=60,check=True).stdout
root=Path(sys.argv[1]).resolve()
tag=sys.argv[2]
dest=root/tag
dest.mkdir(parents=True)
tool=Path(shutil.copyfile(Path(os.environ['TEMP'])/'vay.exe',dest/'vay.exe'))
for name in ('../machine.c','surface.cpp','bindings.inc','surface.inc','lower.inc','compiler.cpp','build.ps1'):
    shutil.copyfile(name,dest/Path(name).name)
def digest(b):return hashlib.sha256(b).hexdigest()
result=dict(tag=tag,os=platform.platform(),cpu=platform.processor(),gcc=run('gcc','-dumpfullversion').decode().strip(),compiler_sha=digest(tool.read_bytes()),compiler_bytes=tool.stat().st_size)
c=dest/'format.c'
c.write_bytes((dest/'machine.c').read_bytes()+b"""
#include <windows.h>
int main(void){
 LARGE_INTEGER a,b,hz; QueryPerformanceFrequency(&hz);
 char buf[64]; unsigned long long hash=5381;
 QueryPerformanceCounter(&a);
 for(int i=0;i<20000;i++){
  format_number(buf,(double)(i*93731-910000000));
  for(char* p=buf;*p;p++)hash=hash*33+(unsigned char)*p;
 }
 QueryPerformanceCounter(&b);
 printf("%.6f %llu\\n",1000.0*(b.QuadPart-a.QuadPart)/hz.QuadPart,hash);
}
""")
run('gcc','-Os','-std=c11',c,'-o',dest/'format.exe')
def format_ms():
    ms,checksum=run(dest/'format.exe').split()
    return [float(ms),checksum.decode()]
result['format']=[format_ms() for _ in range(5)]
fields='@A.Cn{}Ui{"surface","root","Stress","auto"}Ui{"define","item","0","auto"}'
fields+=''.join('Ui{"field","v%d","int","%d"}'%(i,i) for i in range(16))
fields+='Ui{"label","label","{prop} {@v15}","body"}Ge{}Ui{"grid","list","230","auto"}'
fields+=''.join('Ui{"use","u%d","Row %d","item;-"}'%(i,i) for i in range(64))+'Ge{}'
cases={'fields':fields,'form':'@A.'+'N{123}'*249+'N{7}N{2}N{0}C{249,250,251,2}V{251}','mixed':'@A.N{7}N{2}N{0}'+''.join('C{0,1,2,%d}'%(i%4) for i in range(248))}
for name,src in cases.items():
    file=dest/(name+'.vay')
    file.write_text(src,encoding='utf8')
    exe=dest/(name+'.exe')
    start=time.perf_counter_ns()
    run(tool,'build',file,exe)
    build=(time.perf_counter_ns()-start)/1e6
    measurements=[]
    for _ in range(5):
        start=time.perf_counter_ns()
        p=subprocess.Popen([exe,'--smoke'],stdout=subprocess.PIPE,stderr=subprocess.PIPE)
        info=psutil.Process(p.pid)
        peak=0
        while p.poll() is None:
            try:peak=max(peak,info.memory_info().peak_wset)
            except psutil.NoSuchProcess:break
            if time.perf_counter_ns()-start>30e9:p.kill();raise RuntimeError('timeout')
            time.sleep(.002)
        out,err=p.communicate(timeout=5)
        if p.returncode:raise RuntimeError(err)
        normalized=b'\n'.join(line for line in out.splitlines() if b'paints' not in line)
        measurements.append([(time.perf_counter_ns()-start)/1e6,peak,digest(normalized)])
    result[name]=dict(build_ms=build,bytes=exe.stat().st_size,runs=measurements,src=digest(src.encode()))
    print(name,result[name]['bytes'],round(build,2),statistics.median(m[0] for m in measurements),statistics.median(m[1] for m in measurements),flush=True)
print('format ms',statistics.median(r[0] for r in result['format']))
(dest/'results.json').write_text(json.dumps(result,indent=2))
if tag!='base':
    old=json.loads((root/'base/results.json').read_text())
    for key in cases:
        if old[key]['src']!=result[key]['src'] or [x[2] for x in old[key]['runs']]!=[x[2] for x in result[key]['runs']]:raise RuntimeError(key)
    if old['format'][0][1]!=result['format'][0][1]:raise RuntimeError('format mismatch')
    print('identical smoke outputs and format checksum')
