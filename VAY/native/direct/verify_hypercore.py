"""Win64 native integrity gate and loopback benchmark. No off-machine requests."""
from pathlib import Path
import sys,subprocess,tempfile,time,json,random,struct,statistics,threading
from http.server import HTTPServer,BaseHTTPRequestHandler
tool=Path(sys.argv[1]).resolve()
def run(*args,fail=False):
    p=subprocess.run(args,capture_output=True,timeout=25)
    if fail:
        if p.returncode not in (1,2,3) or p.stdout:raise RuntimeError((args,p.returncode,p.stdout))
    elif p.returncode:raise RuntimeError((args,p.stderr))
    return p.stdout
def check(ok,msg):
    if not ok:raise RuntimeError(msg)
with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)
    src=root/'input.vay'
    source=Path(__file__).resolve().parent
    simd=root/'vectors.cpp'
    simd.write_text('''#include "numeric.inc"
#include <random>
int main(){
 std::mt19937 rng(924);
 for(int n=0;n<=64;n++)for(int pass=0;pass<100;pass++){
  int x[67],total=0;int* v=x+pass%4;
  for(int j=0;j<n;j++){
   v[j]=pass==0?99999:pass==1?-99999:int(rng()%199999)-99999;
   total+=v[j];
  }
  if(sumBounded(v,n)!=total)return 1;
 }
}''')
    run('g++','-I',source,'-O2','-static',simd,'-o',root/'vectors.exe')
    run(root/'vectors.exe')
    print('PASS 6500 bounded SIMD comparisons')
    def build(name,code,mode='build'):
        src.write_text('@A.'+code,encoding='utf8')
        exe=root/(name+'.exe')
        run(tool,mode,src,exe)
        return exe
    for j,code in enumerate(['N{3}N{7}N{1}C{0,1,2,0}B{0,1,0}C{0,1,2,1}',
           'N{4}N{0}C{0,1,1,3}','N{5}N{2}N{0}C{0,1,2,3}',
           'N{8}N{4}N{0}C{0,1,2,3}V{2}','N{2147483647}C{0,0,0,2}',
           'N{8}N{4}C{0,1,0,2}C{0,1,0,2}','I{5}N{2}N{0}C{0,1,2,2}']):
        a=build('form'+str(j),code)
        b=build('ref'+str(j),code,'build-c')
        check(run(a,'--smoke')==run(b,'--smoke'),'IR mismatch')
    for bad in ['Reduce{"i32","sum","file",0}','Reduce{"i32","sum","file",17}','Reduce{"i32","sum","http",2}','Reduce{"u8","sum","file",1}','Reduce{"i32","sum","file",2}N{0}']:
        src.write_text('@A.'+bad)
        run(tool,'check',src,fail=True)
    exes=[build(k,'Reduce{"i32","sum","'+mode+'",'+str(n)+'}') for k,mode,n in [('one','file',1),('four','file',4),('net','http',1)]]
    for i,exe in enumerate(exes):
        run(exe,'--smoke')
        imports=run('objdump','-p',exe).lower()
        check((b'winhttp.dll' in imports)==(i==2) and b'gdiplus.dll' not in imports,'module selection')
    rng=random.Random(49218)
    file=root/'data.bin'
    def expect(exe,arg,expected):
        start=time.perf_counter_ns()
        result=json.loads(run(exe,arg))
        ms=(time.perf_counter_ns()-start)/1e6
        check(result==expected,(result,expected))
        return ms
    for n in (0,1,2,3,4,5,65535,65536,65537,262145):
        values=([-2147483648,2147483647]+[rng.randint(-2**31,2**31-1) for _ in range(n)])[:n]
        file.write_bytes(struct.pack('<%di'%n,*values))
        for exe in exes[:2]:expect(exe,file,dict(count=n,sum=sum(values)))
    file.write_bytes(b'bad')
    run(exes[0],file,fail=True)
    data=rng.randbytes(8*1024*1024)
    file.write_bytes(data)
    result=dict(count=len(data)//4,sum=sum(x[0] for x in struct.iter_unpack('<i',data)))
    class Handler(BaseHTTPRequestHandler):
        def log_message(self,*args):pass
        def do_GET(self):
            payload=data if self.path=='/data' else data[:12]
            self.send_response(302 if self.path=='/redirect' else 200)
            if self.path=='/redirect':self.send_header('Location','/data')
            self.send_header('Content-Length',str(len(payload)+{'/bad':1,'/short':4}.get(self.path,0)))
            self.end_headers()
            if self.path=='/split':
                self.wfile.write(payload[:3]);time.sleep(.02);self.wfile.write(payload[3:])
            else:self.wfile.write(payload)
    with HTTPServer(('127.0.0.1',0),Handler) as server:
        threading.Thread(target=server.serve_forever,daemon=True).start()
        local='http://127.0.0.1:'+str(server.server_port)
        small=dict(count=3,sum=sum(struct.unpack('<iii',data[:12])))
        expect(exes[2],local+'/split',small)
        for path in ('/redirect','/bad','/short'):run(exes[2],local+path,fail=True)
        times={k:[] for k in ('one','four','net','small')}
        for i in range(8):
            for j in ([0,1,2,3] if i%2 else [3,2,1,0]):
                key=list(times)[j]
                times[key].append(expect(exes[min(j,2)],file if j<2 else local+('/data' if j==2 else '/small'),small if j==3 else result))
        server.shutdown()
    report=dict(samples_ms=times,bytes=[p.stat().st_size for p in exes],payload_bytes=len(data),reference=result)
    for key,values in times.items():
        ms=statistics.median(values[1:])
        print(key,'median ms',round(ms,3),'MiB/s',round(8000/ms,2) if key!='small' else '-')
    if len(sys.argv)>2:Path(sys.argv[2]).write_text(json.dumps(report,indent=2))
print('PASS native reductions, form parity, failure paths and loopback')
