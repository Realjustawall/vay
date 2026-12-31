"""Run from an empty working directory with a frozen Win64 compiler."""
import argparse,hashlib,json,os,random,shutil,subprocess,tempfile,time
from pathlib import Path
def digest(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def run(*args,rc=0):
    result=subprocess.run(args,capture_output=True,timeout=40)
    if result.returncode!=rc:raise RuntimeError((args,result.returncode,result.stdout,result.stderr))
    return result.stdout.decode().replace('\r\n','\n')
def check(ok,msg):
    if not ok:raise RuntimeError(msg)
p=argparse.ArgumentParser()
p.add_argument("compiler",type=Path)
p.add_argument("directory",type=Path)
args=p.parse_args()
root=args.directory.resolve()
root.mkdir(parents=True,exist_ok=False)
tool=Path(shutil.copyfile(args.compiler,root/'vay.exe'))
os.chdir(root)
os.environ['TEMP']=os.environ['TMP']=str(root)
frozen=digest(tool)
src=root/'lab.vay'
exe=root/'lab.exe'
def u(*args):return 'Ui{'+','.join(json.dumps(v) for v in args)+'}\n'
def end():return 'Ge{}\n'
base='@A.Cn{}\n'+u('surface','root','Binding test','base')
base+=u('theme','paper','-','paper=#f6f5f2;ink=#202837;accent=#5145b0;edge=#a29edf;shade=#23204b')
base+=u('theme','night','paper','paper=#10121c;ink=#f6f5f2')
base+=u('style','base','paper','ink;16;0;16;12')+u('style','tile','-','ink;20;14;18;10;-;edge;2;255;250')
base+=u('style','hot','accent','paper;16;12;10;6;shade;edge;2;240;350')
decl=u('define','unit','0','tile')+u('input','step','int','2')+u('input','title','text','Default')
decl+=u('field','line.values','int[]','8,13')+u('field','line.active','bool','false')
decl+=u('field','line.delta','int','0')+u('field','line.status','text','Before')
decl+=u('event','advance','add:line.delta:@step|push:line.values:@line.delta|reverse:line.values|flip:line.active|set:line.status:After','-')
decl+=u('event','trim','pop:line.values','-')
decl+=u('label','title','{@title}   /   {@line.status}','tile')
decl+=u('label','summary','{@line.values:count} items   /   sum {@line.values:sum}','tile')
decl+=u('each','values','line.values','tile')
decl+=u('when','details','line.active','base')+u('label','delta','Delta {@line.delta}','base')+end()
decl+=u('row','bar','2,1','base')+u('button','act','Advance;emit:advance','hot')+u('button','trim','Trim;emit:trim','hot')+end()+end()
body=u('row','columns','3,2','base')+u('use','left','','unit;-;step=5;title=First')+u('use','right','','unit;-;step=7;title=Second')+end()
body+=u('label','external','{data:check|Unbound}','base')+u('button','change','Theme;theme','hot')
program=base+decl+body
data=root/'values.txt'
data.write_text('check=Bound from disk',encoding='utf8')
errors=[
 ('step=5','step=five'),('step=5','line.delta=1'),('step=5','missing=0'),('step=5','step=1;step=2'),
 ('8,13','8,bad'),('8,13',','.join(['1']*65)),('push:line.values','push:step'),
 ('flip:line.active','flip:line.delta'),('reverse:line.values','exec:line.values'),
 ('@line.values:sum','@line.values:bad'),('emit:advance','emit:none'),('2,1','0,1'),
 ('2,1','1'),('edge;2;240','edge;2;256'),('edge;2;240','edge;22;240'),('350','3001')]
for old,new in errors:
    check(old in program,old)
    src.write_text(program.replace(old,new,1),encoding='utf8')
    diag=json.loads(run(tool,'diagnose',src,rc=1))
    check(not diag['ok'] and diag['phase']=='parse',diag)
src.write_text(program,encoding='utf8')
start=time.perf_counter()
run(tool,'build',src,exe)
elapsed=time.perf_counter()-start
output=run(exe,'--snapshot','--data',data)
(root/'execution.log').write_text(output)
for width in [390,1160]:
    rects={s[2]:list(map(int,s[3:])) for line in output.splitlines() if (s:=line.split()) and s[:2]==['layout',str(width)]}
    left,right=rects['left'],rects['right']
    if width==390:check(left[0]==right[0] and left[1]<right[1],'stack at narrow width')
    else:check(left[1]==right[1] and left[2]>right[2],'fractional row')
for value in ('left.line.values=5,13,8','right.line.values=8,13','left.line.values=5,13','right.line.values=7,13,8','left.line.active=true','left.line.status=After','right.line.delta=7'):
    check('cell '+value+'\n' in output,value)
check(output.index('right.line.values=8,13')<output.index('right.line.values=7,13,8'),'sibling isolation')
for _ in range(3):check(run(exe,'--smoke','--data',data).split('cell ')[1:]==output.split('cell ')[1:],'unstable state')
check(digest(tool)==frozen,'changed compiler')
report=dict(compiler_sha256=frozen,build_ms=round(elapsed*1000,2),bytes=exe.stat().st_size,rejected=len(errors),runs=4)
(root/'report.json').write_text(json.dumps(report,indent=2))
print(report)
