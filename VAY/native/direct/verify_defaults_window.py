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
    def field():return sample(54,140,224,34)
    def left():return sample(65,261,154,36)
    def right():return sample(616,261,154,36)
    def reminder():return sample(40,445,700,64)
    click(85,151)
    empty=field()
    for ch in "Kim":u.SendMessageW(h,258,ord(ch),0)
    time.sleep(.18)
    check('typed field',empty,field())
    for _ in range(3):u.SendMessageW(h,258,8,0)
    time.sleep(.18)
    if empty!=field():raise RuntimeError('backspace')
    first,second=left(),right()
    click(121,319)
    check('first counter',first,left())
    if right()!=second:raise RuntimeError('sibling changed')
    click(477,319)
    if left()!=first:raise RuntimeError('undo')
    click(695,319)
    check('second counter',second,right())
    if left()!=first:raise RuntimeError('first changed')
    old=reminder()
    click(580,409)
    check('reveal',old,reminder())
    click(580,409)
    if old!=reminder():raise RuntimeError('hide')
    print('PASS backspace, isolation, undo and hide')
finally:
    if h:u.PostMessageW(h,16,0,0)
    try:p.wait(4)
    except subprocess.TimeoutExpired:p.terminate()
    tmp.cleanup()
