"""Windows-only driver probe. Real device bytes, synthetic lifetimes. No ML claims."""
import ctypes as c,json,os,random,statistics,subprocess,sys,tempfile,time
from pathlib import Path
drv=c.WinDLL(str(Path(os.environ['SystemRoot'])/'System32/nvcuda.dll'))
def call(symbol,*args):
    status=getattr(drv,'cu'+symbol)(*args)
    if status:raise RuntimeError(symbol,status)
def free_bytes():
    free,total=c.c_size_t(),c.c_size_t()
    call('MemGetInfo_v2',c.byref(free),c.byref(total))
    return free.value,total.value
def allocate(n):
    ptr=c.c_uint64()
    call('MemAlloc_v2',c.byref(ptr),c.c_size_t(n))
    return ptr
def test():
    sz=4*1024*1024
    fences=[(i,i+2) for i in range(8)]
    available,total=free_bytes()
    if available<256*1024**2:raise RuntimeError('Less than 256 MiB available')
    with tempfile.TemporaryDirectory() as d:
        path=Path(d)/'inputs.txt'
        path.write_text(f'{available} 256\n'+''.join(f'{a} {b} {sz}\n' for a,b in fences))
        plan=json.loads(subprocess.check_output([sys.argv[1],'plan-memory',path]))
    assert plan['fits'] and plan['arena']==2*sz
    methods={'dedicated':(len(fences)*sz,[i*sz for i in range(len(fences))]),'reuse':(plan['arena'],plan['offsets'])}
    output=c.create_string_buffer(sz)
    results={key:dict(requested_bytes=n,ms=[],free_before=[],free_after_touch=[]) for key,(n,_) in methods.items()}
    sequence=list(methods)
    rng=random.Random(57231)
    for trial in range(31):
        rng.shuffle(sequence)
        for key in sequence:
            n,offsets=methods[key]
            entry=results[key]
            entry['free_before'].append(free_bytes()[0])
            ptr=allocate(n)
            try:
                call('MemsetD8_v2',ptr,0,c.c_size_t(n))
                call('CtxSynchronize')
                entry['free_after_touch'].append(free_bytes()[0])
                elapsed=0
                for t in range(10):
                    # Synchronous readback is the completion fence for last use.
                    for i,(a,b) in enumerate(fences):
                        if b!=t:continue
                        call('MemcpyDtoH_v2',output,c.c_uint64(ptr.value+offsets[i]),c.c_size_t(sz))
                        if output.raw.count(bytes([i+1]))!=sz:raise RuntimeError('changed tensor',i)
                    start=time.perf_counter_ns()
                    for i,(a,b) in enumerate(fences):
                        if a==t:call('MemsetD8_v2',c.c_uint64(ptr.value+offsets[i]),i+1,c.c_size_t(sz))
                    call('CtxSynchronize')
                    elapsed+=time.perf_counter_ns()-start
                entry['ms'].append(elapsed/1e6)
            finally:call('MemFree_v2',ptr)
    for entry in results.values():
        a=entry['ms'][1:]
        entry.update(median=statistics.median(a),p95=sorted(a)[28],p99=max(a))
    return dict(total=total,available=available,workload='8 x 4MiB fill, sync and full readback. Times cover fill and sync only.',plan=plan,results=results)
call('Init',0)
dev=c.c_int()
call('DeviceGet',c.byref(dev),0)
ctx=c.c_void_p()
call('DevicePrimaryCtxRetain',c.byref(ctx),dev)
try:
    call('CtxSetCurrent',ctx)
    print(json.dumps(test(),indent=2))
finally:
    call('CtxSetCurrent',None)
    call('DevicePrimaryCtxRelease_v2',dev)
