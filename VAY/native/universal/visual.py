"""Compare unscaled desktop client pixels using isolated, empty portable libraries."""
import ctypes as c,ctypes.wintypes as w,hashlib,json,subprocess,sys,time,shutil
from pathlib import Path
from PIL import Image,ImageChops
u,g=c.windll.user32,c.windll.gdi32
u.SetProcessDPIAware()
def frame(h):
 r=w.RECT();u.GetClientRect(h,c.byref(r))
 width,height=r.right,r.bottom
 dc=u.GetDC(h);mem=g.CreateCompatibleDC(dc)
 bmp=g.CreateCompatibleBitmap(dc,width,height);old=g.SelectObject(mem,bmp)
 try:
  assert u.PrintWindow(h,mem,3)
  g.SelectObject(mem,old)
  info=(c.c_int*10)(40,width,-height,0x200001)
  buf=c.create_string_buffer(width*height*4)
  assert g.GetDIBits(mem,bmp,0,height,buf,info,0)==height
  return Image.frombytes('RGB',(width,height),buf.raw,'raw','BGRX')
 finally:
  g.SelectObject(mem,old);g.DeleteObject(bmp);g.DeleteDC(mem);u.ReleaseDC(h,dc)
def capture(folder,source):
 folder.mkdir()
 for f in ['VayFy.exe','covers.webp']:shutil.copyfile(source/f,folder/f)
 p=subprocess.Popen([folder/'VayFy.exe'])
 h=0
 try:
  time.sleep(2)
  while True:
   h=u.FindWindowExW(0,h,'VayGraphics',None)
   assert h
   pid=w.DWORD();u.GetWindowThreadProcessId(h,c.byref(pid))
   if pid.value==p.pid:break
  lib=u.FindWindowExW(h,0,'VayLocalLibrary',None)
  assert lib
  def snap(name):
   time.sleep(.45)
   im=frame(h)
   assert sum(ch[1]-ch[0] for ch in im.getextrema())>150
   im.save(folder/(name+'.png'))
  def tap(x,y):
   r=w.RECT();u.GetClientRect(h,c.byref(r))
   xy=int(x*r.right/1440)+(int(y*r.bottom/900)<<16)
   for msg in (513,514):u.SendMessageW(h,msg,int(msg==513),xy)
  snap('library')
  tap(32,96);snap('compact')
  tap(42,96);tap(499,32);snap('home')
  edit=u.GetDlgItem(h,740)
  assert u.SendMessageW(edit,12,0,c.c_wchar_p('Piano'))
  snap('search')
  assert u.SendMessageW(edit,14,0,0)==5
  u.SendMessageW(edit,12,0,c.c_wchar_p(''))
  for item,label in [(11,'liked'),(12,'recent')]:
   u.SendMessageW(u.GetDlgItem(lib,item),245,0,0);snap(label)
  u.SetWindowPos(h,0,0,0,990,700,6);snap('resized')
 finally:
  if h:u.PostMessageW(h,16,0,0)
  try:p.wait(timeout=5)
  except subprocess.TimeoutExpired:p.terminate()
root=Path(sys.argv[3])
root.mkdir()
capture(root/'before',Path(sys.argv[1]))
capture(root/'after',Path(sys.argv[2]))
report={}
for f in (root/'before').glob('*.png'):
 a,b=Image.open(f),Image.open(root/'after'/f.name)
 assert a.size==b.size
 report[f.stem]=dict(size=a.size,baseline=hashlib.sha256(f.read_bytes()).hexdigest(),bounds=ImageChops.difference(a,b).getbbox())
print(json.dumps(report,indent=2))
assert len(report)==7 and all(not item['bounds'] for item in report.values())

