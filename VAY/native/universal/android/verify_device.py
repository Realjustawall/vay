"""Run on a dedicated, unlocked Android emulator with the calculator APK installed."""
import argparse
import re
import subprocess
import time
import xml.etree.ElementTree as ET

def check(adb, serial):
    if not re.fullmatch('emulator-[0-9]+', serial):
        raise ValueError('Use an isolated Android emulator')
    def shell(*args):
        return subprocess.check_output([adb,'-s',serial,'shell',*map(str,args)],timeout=25).decode().strip()
    if shell('getprop','sys.boot_completed')!='1':
        raise RuntimeError('Wait for the emulator to finish booting')
    package='dev.vay.form'
    shell('am','force-stop',package)
    launch=shell('am','start','-W','-n',package+'/.Form')
    if 'Status: ok' not in launch: raise RuntimeError(launch)
    def view():
        path='/data/local/tmp/vay-calculator.xml'
        if 'dumped to' not in shell('uiautomator','dump',path):
            raise RuntimeError('Accessibility snapshot unavailable')
        doc=ET.fromstring(shell('cat',path))
        nodes=[n.attrib for n in doc.iter('node') if n.get('package')==package]
        if not nodes: raise RuntimeError('Calculator is obscured or crashed')
        return nodes
    def tap(n):
        x,y,r,b=map(int,re.findall(r'\d+',n['bounds']))
        shell('input','tap',(x+r)//2,(y+b)//2)
    def edit(i,value):
        tap([n for n in view() if n['class']=='android.widget.EditText'][i])
        shell('input','keyevent',123,67,67,67)
        if value: shell('input','text',value)
        if 'mInputShown=true' in shell('dumpsys','input_method'):
            shell('input','keyevent',4)
    def result(nodes):
        return nodes[next(i for i,n in enumerate(nodes) if n['text']=='Result')+1]['text']
    edit(0,'15')
    edit(1,'3')
    for op,expected in zip('+-*/',['18','12','45','5']):
        tap(next(n for n in view() if n['text']==op))
        actual=result(view())
        print(op,actual,flush=True)
        if actual!=expected: raise RuntimeError((op,actual,expected))
    keys=['accelerometer_rotation','user_rotation']
    saved={k:shell('settings','get','system',k) for k in keys}
    try:
        shell('settings','put','system',keys[0],0)
        before=view()[0]['bounds']
        shell('settings','put','system',keys[1],1)
        time.sleep(1)
        after=view()
        if after[0]['bounds']==before or result(after)!='5':
            raise RuntimeError('Rotation or state restoration failed')
        print('Rotated and restored result',flush=True)
    finally:
        for key in reversed(keys):
            value=saved[key]
            if value=='null': shell('settings','delete','system',key)
            else: shell('settings','put','system',key,value)
    time.sleep(1)
    edit(1,'0')
    tap(next(n for n in view() if n['text']=='/'))
    nodes=view()
    if result(nodes)!='5' or not any(n['text']=='Cannot divide by zero.' for n in nodes):
        raise RuntimeError('Division error behavior failed')
    print('Zero divisor preserved previous result',flush=True)
    edit(1,'')
    tap(next(n for n in view() if n['text']=='+'))
    nodes=view()
    if result(nodes)!='5' or not any(n['text']=='Enter two valid numbers.' for n in nodes):
        raise RuntimeError('Empty input behavior failed')
    print('Invalid input preserved previous result')

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('serial')
    parser.add_argument('--adb',default='adb')
    args=parser.parse_args()
    check(args.adb,args.serial)
