"""Exercise the surface fixture through a real Win32 window, without moving the system cursor."""
import ctypes as c
from ctypes import wintypes as w
import subprocess,sys,time
u=c.windll.user32
g=c.windll.gdi32
u.SetProcessDPIAware()
from pathlib import Path
import tempfile
tmp=tempfile.TemporaryDirectory()
data=Path(tmp.name)/'input.txt'
data.write_text('period=FIRST',encoding='utf8')
import psutil,json
started=time.perf_counter()
p=subprocess.Popen([sys.argv[1],'--data',str(data)])
h=None
try:
    for retry in range(100):
        @c.WINFUNCTYPE(w.BOOL,w.HWND,w.LPARAM)
        def find(hwnd,_):
            global h
            pid=w.DWORD()
            u.GetWindowThreadProcessId(hwnd,c.byref(pid))
            name=c.create_unicode_buffer(256)
            u.GetClassNameW(hwnd,name,256)
            if pid.value==p.pid and name.value=='VaySurface':
                h=hwnd
                return False
            return True
        u.EnumWindows(find,0)
        if h:break
        time.sleep(.05)
    if not h:raise RuntimeError('no Surface window')
    rect=w.RECT(0,0,1160,800)
    u.AdjustWindowRect(c.byref(rect),0xcf0000,False)
    u.SetWindowPos(h,0,-4500,0,rect.right-rect.left,rect.bottom-rect.top,20)
    first_handle_ms=(time.perf_counter()-started)*1000
    time.sleep(.6)
    def sample(x,y,width,height):
        u.UpdateWindow(h)
        dc=u.GetDC(h)
        mem=g.CreateCompatibleDC(dc)
        bmp=g.CreateCompatibleBitmap(dc,1160,800)
        old=g.SelectObject(mem,bmp)
        try:
            if not u.PrintWindow(h,mem,3):
                time.sleep(.2)
                raise RuntimeError(('capture',p.poll(),u.IsWindow(h),mem,bmp))
            return tuple(g.GetPixel(mem,i,j) for i in range(x,x+width,4) for j in range(y,y+height,3))
        finally:
            g.SelectObject(mem,old)
            g.DeleteObject(bmp)
            g.DeleteDC(mem)
            u.ReleaseDC(h,dc)
    def click(x,y):
        xy=x+(y<<16)
        u.SendMessageW(h,513,1,xy)
        u.SendMessageW(h,514,0,xy)
        time.sleep(.3)
    def check(name,a,b):
        if a==b:raise RuntimeError(name+' unchanged')
        print('PASS',name)
    process=psutil.Process(p.pid)
    def stats():
        m=process.memory_info()
        return dict(rss=m.rss,private=m.private,handles=process.num_handles(),gdi=u.GetGuiResources(w.HANDLE(int(p._handle)),0))
    def key(code):u.SendMessageW(h,256,code,0)
    def left():return sample(52,52,450,154)
    def right():return sample(725,52,314,154)
    before=left(),right()
    key(9)
    time.sleep(.1)
    key(13)
    time.sleep(.45)
    check('keyboard changes first state',before[0],left())
    if before[1]!=right():raise RuntimeError('sibling changed')
    original=stats()
    cpus=process.cpu_times()
    time.sleep(1)
    after=process.cpu_times()
    idle=after.user+after.system-cpus.user-cpus.system
    timings=[]
    for i in range(80):
        start=time.perf_counter()
        key(13)
        u.UpdateWindow(h)
        timings.append(round(1000*(time.perf_counter()-start),3))
    time.sleep(.6)
    final=stats()
    if final['gdi']>original['gdi']+3:raise RuntimeError('GDI count growth')
    sorted_ms=sorted(timings)
    result=dict(handle_ms=round(first_handle_ms,2),before=original,after=final,idle_cpu_seconds=idle,
                dispatch_and_repaint_ms=timings,median_ms=(sorted_ms[39]+sorted_ms[40])/2,p95_ms=sorted_ms[75])
    Path(sys.argv[1]).with_suffix('.metrics.json').write_text(json.dumps(result,indent=2))
    del result['dispatch_and_repaint_ms']
    print(result)
finally:
    if h:u.PostMessageW(h,16,0,0)
    try:p.wait(4)
    except subprocess.TimeoutExpired:p.terminate()
    tmp.cleanup()
