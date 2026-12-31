"""Run using Linux Python on x86-64. No source parsing or interpreter in the outputs."""
import ctypes as c
import json,random,struct,subprocess as sp,sys,tempfile,shutil
from pathlib import Path
root=Path(sys.argv[1]).resolve()
for name,arch in [('calculator.so',62),('arm.so',183),('probe.so',183),('sum.elf',62)]:
    p=root/name
    b=p.read_bytes()
    assert b[:7]==b'\x7fELF\x02\x01\x01' and struct.unpack_from('<H',b,18)[0]==arch
    assert struct.unpack_from('<H',b,16)[0]==(2 if name.endswith('.elf') else 3)
    ph=struct.unpack_from('<Q',b,32)[0]
    size,count=struct.unpack_from('<HH',b,54)
    for i in range(count):
        t,flags,off,_,_,length,_,align=struct.unpack_from('<IIQQQQQQ',b,ph+size*i)
        if t==1:
            assert flags&3!=3 and off+length<=len(b)
            if name=='probe.so':assert align>=16384
        if t==2:
            assert all(struct.unpack_from('<q',b,x)[0]!=1 for x in range(off,off+length,16))
    print(name,len(b),'ELF header and segment checks passed')
m=c.CDLL(str(root/'calculator.so'))
assert m.vay_slots_v1()==3 and m.vay_rows_v1()==7
v=(c.c_double*3)()
event=m.vay_event_v1
event.argtypes=[c.POINTER(c.c_double),c.c_uint,c.c_uint,c.c_double]
assert m.vay_init_v1(v,2)==1 and m.vay_init_v1(v,3)==0
assert event(v,2,0,4)==1 and event(v,3,7,0)==6
assert event(v,3,0,15)==0 and event(v,3,1,3)==0
for i,expected in enumerate([18,12,45,5],3):
    assert event(v,3,i,0)==0 and v[2]==expected
assert event(v,3,1,0)==0 and event(v,3,6,0)==4 and v[2]==5
assert event(v,3,0,float('nan'))==0 and event(v,3,3,0)==3 and v[2]==5
print('Calculator ABI, storage, four operations and error behavior passed')
with tempfile.TemporaryDirectory() as d:
    exe=Path(d)/'sum'
    shutil.copyfile(root/'sum.elf',exe)
    exe.chmod(0o700)
    sp.run([exe,'--smoke'],check=True)
    rng=random.Random(7)
    source=Path(d)/'data'
    for n in (0,1,4,16383,16384,16385,200003):
        a=[rng.randrange(-2**31,2**31) for _ in range(n)]
        source.write_bytes(struct.pack('<%di'%n,*a))
        result=sp.check_output([exe,source])
        assert json.loads(result)==dict(count=n,sum=sum(a))
    source.write_bytes(b'x')
    assert sp.run([exe,source]).returncode==2
    assert sp.run([exe,source.with_suffix('.missing')]).returncode==3
    print('Linux file reduction, 7 sizes and 2 rejection paths passed')

