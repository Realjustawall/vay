import ctypes as c,struct,sys
from pathlib import Path
k=c.WinDLL('kernel32',use_last_error=True)
P=c.c_void_p
k.LoadLibraryExW.restype=k.FindResourceW.restype=k.LoadResource.restype=k.LockResource.restype=P
module=P(k.LoadLibraryExW(sys.argv[1],None,2))
def resource(kind,id):
 r=P(k.FindResourceW(module,id,kind))
 assert r.value,(kind,id,c.get_last_error())
 return c.string_at(k.LockResource(P(k.LoadResource(module,r))),k.SizeofResource(module,r))
group=resource(14,1)
n=struct.unpack_from('<H',group,4)[0]
assert n==9,n
data=b''
head=group[:6]
for i in range(n):
 e=group[6+14*i:20+14*i]
 blob=resource(3,int.from_bytes(e[12:],'little'))
 assert len(blob)==int.from_bytes(e[8:12],'little')
 head+=e[:12]+struct.pack('<I',6+16*n+len(data))
 data+=blob
print('Verified icon sizes', [group[6+i*14] or 256 for i in range(n)])
Path(sys.argv[2]).write_bytes(head+data)