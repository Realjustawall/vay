"""Exercise the Northstar fixture through a real Win32 window, without moving the system cursor."""
import ctypes as c
from ctypes import wintypes as w
import subprocess,sys,time
u=c.windll.user32
g=c.windll.gdi32
u.SetProcessDPIAware()
p=subprocess.Popen([sys.argv[1]])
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
            if pid.value==p.pid and name.value=='VayAnalytics':
                h=hwnd
                return False
            return True
        u.EnumWindows(find,0)
        if h:break
        time.sleep(.05)
    if not h:raise RuntimeError('no dashboard')
    rect=w.RECT(0,0,1440,975)
    u.AdjustWindowRect(c.byref(rect),0xcf0000,False)
    u.SetWindowPos(h,0,-4500,0,rect.right-rect.left,rect.bottom-rect.top,20)
    time.sleep(.6)
    def sample(x,y,width,height):
        u.UpdateWindow(h)
        dc=u.GetDC(h)
        mem=g.CreateCompatibleDC(dc)
        bmp=g.CreateCompatibleBitmap(dc,1440,975)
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
        time.sleep(.46)
    def check(name,a,b):
        if a==b:raise RuntimeError(name+' unchanged')
        print('PASS',name)
    def kpi():return sample(254,205,165,53)
    def table():return sample(1280,688,125,150)
    check('paint',sample(10,10,10,10),sample(220,10,10,10))
    start=kpi()
    click(1140,110)
    check('range',start,kpi())
    prev=table()
    click(1372,666)
    check('sort',prev,table())
    prev=kpi()
    click(1160,494)
    check('channel',prev,kpi())
    u.SendMessageW(h,256,27,0)
    time.sleep(.15)
    click(360,40)
    prev=kpi()
    for letter in 'zzzz':u.SendMessageW(h,258,ord(letter),0)
    check('search',prev,kpi())
    u.SendMessageW(h,256,27,0)
    time.sleep(.16)
    prev=kpi()
    click(1352,110)
    time.sleep(3.15)
    check('sample feed',prev,kpi())
    click(1352,110)
    prev=kpi()
    click(85,245)
    check('notifications',prev,kpi())
    click(85,245)
    prev=kpi()
    click(85,285)
    check('settings',prev,kpi())
    click(85,285)
    prev=kpi()
    click(85,190)
    check('ledger navigation',prev,kpi())
    click(85,150)
    prev=sample(20,20,150,80)
    click(255,36)
    check('sidebar',prev,sample(20,20,150,80))
    prev=sample(200,10,8,8)
    click(1370,39)
    check('theme',prev,sample(200,10,8,8))
finally:
    if h:u.PostMessageW(h,16,0,0)
    try:p.wait(4)
    except subprocess.TimeoutExpired:p.terminate()
