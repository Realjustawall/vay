"""Functional comparison only. Browser and npm packages belong to the React reference."""
import ctypes as c, json,subprocess,sys,tempfile,time,os
from pathlib import Path
import psutil
u=c.WinDLL('user32')
handle=c.c_void_p
u.GetDlgItem.argtypes=[handle,c.c_int]
u.GetDlgItem.restype=handle
u.SendMessageW.argtypes=[handle,c.c_uint,c.c_size_t,handle]
u.GetWindowThreadProcessId.argtypes=[handle,c.POINTER(c.c_ulong)]
u.PostMessageW.argtypes=[handle,c.c_uint,c.c_size_t,c.c_ssize_t]
def native(app):
    startup=subprocess.STARTUPINFO()
    startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW
    startup.wShowWindow=0
    proc=subprocess.Popen([app],startupinfo=startup)
    found=[]
    @c.WINFUNCTYPE(c.c_int,handle,c.c_ssize_t)
    def visit(hwnd,_):
        pid=c.c_ulong()
        u.GetWindowThreadProcessId(hwnd,c.byref(pid))
        if pid.value==proc.pid and u.GetDlgItem(hwnd,4):
            found.append(hwnd)
        return 1
    try:
        for _ in range(200):
            u.EnumWindows(visit,0)
            if found:break
            time.sleep(.02)
        win=found[0]
        def ctrl(i):return u.GetDlgItem(win,i)
        result=[]
        for a,b in cases:
            for i,n in enumerate((a,b),1):
                assert u.SendMessageW(ctrl(i),12,0,c.create_unicode_buffer(str(n)))
            u.SendMessageW(ctrl(3),245,0,None)
            buf=c.create_unicode_buffer(100)
            u.SendMessageW(ctrl(4),13,100,buf)
            result.append(float(buf.value))
        memory=psutil.Process(proc.pid).memory_info()
        return dict(results=result,rss=memory.rss,private=memory.private,peak=memory.peak_wset,exe=app.stat().st_size)
    finally:
        if found:u.PostMessageW(found[0],16,0,0)
        try:proc.wait(timeout=3)
        except subprocess.TimeoutExpired:proc.kill();proc.wait()

def react(root,d):
    page=d/'test.html'
    blocks=['<!doctype html><meta charset=utf-8><div id="root"></div><script>const modules={};function require(k){return modules[k]}']
    for name in ['react','scheduler','react-dom','react-dom-client']:
        file=root/('react-dom' if name=='react-dom-client' else name)/'cjs'/(name+'.production.js')
        blocks.append('(function(exports){'+file.read_text(encoding='utf8')+'\n})(modules["'+name+'"]={});')
    blocks.append("""
const r=require("react"),h=r.createElement,flush=require("react-dom").flushSync;
function Form(){
 const [value,set]=r.useState(0);
 return h("div",null,...["price","quantity"].map(key=>h("label",{key},key,h("input",{id:key,defaultValue:"0"}))),
 h("button",{onClick:()=>set(Number(document.querySelector("#price").value)*Number(document.querySelector("#quantity").value))},"Calculate"),
 h("output",null,value))
}
flush(()=>require("react-dom-client").createRoot(document.getElementById("root")).render(h(Form)));
const results=[];
for(const [x,y] of CASES){
 document.querySelector("#price").value=x;
 document.querySelector("#quantity").value=y;
 flush(()=>document.querySelector("button").click());
 results.push(+document.querySelector("output").textContent);
}
document.body.textContent="RESULT="+JSON.stringify(results);
</script>""".replace('CASES',json.dumps(cases)))
    page.write_text('\n'.join(blocks),encoding='utf8')
    edge=Path(os.environ['ProgramFiles(x86)'])/'Microsoft/Edge/Application/msedge.exe'
    p=subprocess.run([edge,'--headless','--no-first-run','--disable-background-networking','--disable-sync','--user-data-dir='+str(d/'profile'),'--dump-dom',page.as_uri()],timeout=45,capture_output=True)
    data=p.stdout.decode('utf8')
    assert '<body>RESULT=' in data,(p.returncode,data[:120])
    return json.loads(data.split('<body>RESULT=')[1].split('<')[0])
cases=[(a,b) for a in (-12,0,1,7,23,1.5) for b in (0,1,-31,2.5)]
with tempfile.TemporaryDirectory() as folder:
    root=Path(folder)
    report={}
    expected=[a*b for a,b in cases]
    for target in ('windows-x64','windows-pe-x64'):
        app=root/(target+'.exe')
        subprocess.run([sys.argv[1],'build-native','native/universal/form.vay',app,target],capture_output=True,check=True)
        report[target]=native(app)
        assert report[target]['results']==expected
    report['react']=react(Path(sys.argv[2]),root)
    assert report['react']==expected
    print(json.dumps(report,indent=2))
