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
    def primary():return sample(231,278,24,21)
    def meter():return sample(171,244,48,10)
    def ring():return sample(65,262,130,8)
    xy=267+(285<<16)
    initial=primary()
    u.SendMessageW(h,512,0,xy)
    u.UpdateWindow(h)
    hovered=primary()
    print('hover comparison',hex(initial[0]),hex(hovered[0]),initial!=hovered)
    u.SendMessageW(h,513,1,xy)
    u.UpdateWindow(h)
    check('press',hovered,primary())
    start=meter()
    u.SendMessageW(h,514,0,xy)
    frames=[]
    for _ in range(6):
        time.sleep(.012)
        frames.append(meter())
    time.sleep(.29)
    end=meter()
    check('meter update',start,end)
    print('Observed intermediate frame',any(m!=start and m!=end for m in frames))
    unfocused=ring()
    click(10,12)
    u.SendMessageW(h,256,27,0)
    time.sleep(.1)
    unfocused=ring()
    u.SendMessageW(h,256,9,0)
    time.sleep(.12)
    check('tab focus ring',unfocused,ring())
    old=sample(2,2,24,24)
    click(165,373)
    check('theme',old,sample(2,2,24,24))
    check('hover',initial,hovered)
finally:
    if h:u.PostMessageW(h,16,0,0)
    try:p.wait(4)
    except subprocess.TimeoutExpired:p.terminate()
    tmp.cleanup()
