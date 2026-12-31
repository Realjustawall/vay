"""Independent rendering and parser tests, without template dependencies."""
import sys,tempfile,subprocess,hashlib
from pathlib import Path
from PIL import Image,ImageChops
tool=Path(sys.argv[1]).resolve()
def run(*args,fail=False):
    p=subprocess.run(args,cwd=args[0].parent if args[0]!=tool else None,capture_output=True,timeout=40)
    if p.returncode!=(1 if fail else 0):raise RuntimeError((args,p.returncode,p.stderr))
    return p.stdout
source="""@A.Cn{}
Ui{"surface","root","Geometry","auto"}
Ui{"variant","box","group","bg=accent;end=ink;angle=0;radius=0,40,0,40;pad=24;shadow=4;small.pad=8"}
Ui{"variant","curve","group","fg=onAccent;height=160;width=5;small.height=88"}
Ui{"variant","word","body","fg=onAccent;align=right;weight=bold;size=20;small.align=left"}
Ui{"stack","outer","","box"}
Ui{"label","line","Signal","word"}
Ui{"vector","signal","M,0,750;L,100,500;C,400,0,580,1000,900,300;L,1000,100","curve"}
Ge{}
"""
def check(ok,msg):
    if not ok:raise RuntimeError(msg)
with tempfile.TemporaryDirectory() as tmp:
    d=Path(tmp)
    src=d/'probe.vay'
    for a,b in [('M,0','L,0'),('750','1001'),('L,100,500','X,0'),('C,400,0','C,0'),('pad=24','pad=81'),('pad=24','pad=12;pad=21'),('align=right','align=auto'),('height=160','height=3000'),('width=5','width=13'),('shadow=4','bad=4'),('radius=0,40,0,40','radius=0,40'),('bg=accent','bg=missing')]:
        src.write_text(source.replace(a,b))
        run(tool,'check',src,fail=True)
    import os

    for name,s in [('styled',source),('plain',source.replace('"box"}','"group"}').replace('"word"}','"body"}').replace('"curve"}','"group"}'))]:
        src.write_text(s)
        exe=d/(name+'.exe')
        run(tool,'build',src,exe)
        run(exe,'--snapshot')
        for mode in ['wide','mobile','dark']:
            im=Image.open(d/(mode+'.png')).convert('RGB')
            if name=='styled':
                if mode=='wide':
                    check(im.getpixel((50,50))!=im.getpixel((1100,60)),'gradient')
                    check(im.getpixel((1119,40))!=im.getpixel((40,40)),'corner')
                    check(sum(1 for r,g,b in im.crop((60,120,1100,245)).get_flattened_data() if min(r,g,b)>240)>500,'vector stroke')
                if mode=='mobile':check(im.getpixel((60,195))==im.getpixel((0,0)),'small height')
            if len(sys.argv)>2:
                dst=Path(sys.argv[2]);dst.mkdir(exist_ok=True)
                (dst/(name+'-'+mode+'.png')).write_bytes((d/(mode+'.png')).read_bytes())
                (dst/(name+'.vay')).write_text(s)
print('PASS geometry, gradients, responsive override and 12 invalid sources')
