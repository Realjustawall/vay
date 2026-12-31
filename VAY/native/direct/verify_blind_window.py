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
    if not h:raise RuntimeError('no test window')
    rect=w.RECT(0,0,1160,800)
    u.AdjustWindowRect(c.byref(rect),0xcf0000,False)
    u.SetWindowPos(h,0,-4500,0,rect.right-rect.left,rect.bottom-rect.top,20)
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
        time.sleep(.36)
    def check(name,a,b):
        if a==b:raise RuntimeError(name+' unchanged')
        print('PASS',name)
    isText=Path(sys.argv[1]).stem=='text'
    if len(sys.argv)==3:
        rect=w.RECT(0,0,780,800)
        u.AdjustWindowRect(c.byref(rect),0xcf0000,False)
        u.SetWindowPos(h,0,-4500,0,rect.right-rect.left,rect.bottom-rect.top,20)
        time.sleep(.45)
        import hashlib
        region=sample(12,12,750,760)
        print(Path(sys.argv[1]).stem,'780px sampled hash',hashlib.sha256(str(region).encode()).hexdigest())
    else:
        fy=155 if isText else 430
        def field():return sample(52,fy-10,196,23)
        click(80,fy)
        empty=field()
        for ch in 'Maple':u.SendMessageW(h,258,ord(ch),0)
        time.sleep(.2)
        check('text input',empty,field())
        dx=366 if isText else 550
        y=264 if isText else 199
        def counts():return [sample(66+j*dx,y,188,29) for j in range(3 if isText else 2)]
        for j in range(len(counts())):
            old=counts()
            click(270+j*dx,323 if isText else 285)
            new=counts()
            if [k for k in range(len(old)) if old[k]!=new[k]]!=[j]:raise RuntimeError('isolation')
            click(99+j*dx,323 if isText else 285)
            if counts()!=old:raise RuntimeError('undo')
        print('PASS independent update and undo')
        def region():return sample(40,455,460,160) if isText else sample(4,4,24,24)
        original=region()
        for _ in range(2):
            click(585,408 if isText else 476)
            if _==0:check('warmup or theme',original,region())
        if original!=region():raise RuntimeError('toggle restore')
        print('PASS toggle restore')
finally:
    if h:u.PostMessageW(h,16,0,0)
    try:p.wait(4)
    except subprocess.TimeoutExpired:p.terminate()
    tmp.cleanup()
