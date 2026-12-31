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
    if not h:raise RuntimeError('no dashboard')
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
        time.sleep(.3)
    def check(name,a,b):
        if a==b:raise RuntimeError(name+' unchanged')
        print('PASS',name)
    name=Path(sys.argv[1]).stem
    px,py,tx,ty,ox,oy,ax,ay,region,sibling={
       'practice':(54,110,540,44,920,46,990,250,(612,163,230,55),(54,390,200,62)),
       'review':(50,110,540,44,920,46,270,366,(60,396,200,30),(614,295,180,90)),
       'stock':(44,38,421,177,110,225,784,141,(600,78,204,40),(880,78,211,40))
    }[name]
    old=sample(*region)
    other=sample(*sibling)
    click(ax,ay)
    check('local state',old,sample(*region))
    if other!=sample(*sibling):raise RuntimeError('state leak')
    old=sample(px,py,190,24)
    data.write_text('period=RELOADED 2027',encoding='utf8')
    u.SendMessageW(h,256,116,0)
    time.sleep(.16)
    updated=sample(px,py,190,24)
    check('file reload',old,updated)
    data.write_text('invalid',encoding='utf8')
    u.PostMessageW(h,256,116,0)
    for _ in range(60):
        dialog=u.GetLastActivePopup(h)
        if dialog and dialog!=h and u.GetWindow(dialog,4)==h:
            u.PostMessageW(dialog,16,0,0)
            break
        time.sleep(.05)
    else:raise RuntimeError('missing reload alert')
    time.sleep(.25)
    if updated!=sample(px,py,190,24):raise RuntimeError('reload lost data')
    old=sample(2,2,12,12)
    click(tx,ty)
    check('theme',old,sample(2,2,12,12))
    old=sample(2,2,12,12)
    click(ox,oy)
    check('overlay',old,sample(2,2,12,12))
    u.SendMessageW(h,256,27,0)
    time.sleep(.2)
    if old!=sample(2,2,12,12):raise RuntimeError('escape')
    print('PASS',name,'independence, rollback and escape')
finally:
    if h:u.PostMessageW(h,16,0,0)
    try:p.wait(4)
    except subprocess.TimeoutExpired:p.terminate()
    tmp.cleanup()
