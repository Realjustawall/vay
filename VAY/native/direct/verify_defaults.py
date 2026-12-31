"""Build semantic probes without any app-specific engine changes."""
from pathlib import Path
import subprocess,sys,tempfile,hashlib
here=Path(__file__).resolve().parent
tool=Path(sys.argv[1]).resolve()
sha=lambda:hashlib.sha256(tool.read_bytes()).hexdigest()
frozen=sha()
def run(*args,rc=0):
    p=subprocess.run(args,capture_output=True,timeout=45)
    if p.returncode!=rc:raise RuntimeError((args,p.returncode,p.stdout,p.stderr))
    return p.stdout.decode()
with tempfile.TemporaryDirectory() as tmp:
    d=Path(tmp)
    for name in ['probe','handoff']:
        src=here/'design-tests'/(name+'.vay')
        exe=d/(name+'.exe')
        run(tool,'build',src,exe)
        run(exe,'--audit-ui')
        output=run(exe,'--smoke')
        if name=='probe':print(run(sys.executable,here/'verify_default_motion.py',exe))
        if name=='handoff':
            if 'app.reminderVisible=true' not in output:raise RuntimeError('event')
            print(run(sys.executable,here/'verify_defaults_window.py',exe))
    heights=[]
    for mode in ['auto-compact','auto','auto-spacious']:
        source='@A.Cn{}Ui{"surface","test","Density","'+mode+'"}Ui{"button","a","Wait;busy","auto"}Ui{"button","b","Off;disabled","secondary"}Ui{"button","c","Mode;theme","auto"}'
        src=d/(mode+'.vay')
        src.write_text(source)
        exe=d/(mode+'.exe')
        run(tool,'build',src,exe)
        report=run(exe,'--smoke').splitlines()[0]
        if '1 controls' not in report:raise RuntimeError(report)
        heights.append(int(report.split()[-1]))
    if not heights[0]<heights[1]<heights[2]:raise RuntimeError(heights)
    print('Density heights',heights)
    src=d/'bad.vay'
    src.write_text('@A.Cn{}Ui{"surface","root","Check","auto"}Ui{"style","bad","paper","paper;18;4;8;0"}Ui{"button","bad","'+'Wide '*50+';inc","bad"}')
    exe=d/'bad.exe'
    run(tool,'build',src,exe)
    warnings=run(exe,'--audit-ui',rc=20)
    if not all(w in warnings for w in ['low-contrast','text-overflow']):raise RuntimeError(warnings)
    print('PASS deliberate contrast and overflow defects')
if sha()!=frozen:raise RuntimeError('compiler changed')
print('PASS frozen',frozen)
