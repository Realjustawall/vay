"""Run from VAY with the direct compiler. Does not modify examples."""
import hashlib, json, subprocess, sys, tempfile
from pathlib import Path

compiler = Path(sys.argv[1]).resolve()
def run(*args, fail=False):
    p = subprocess.run([compiler,*args],capture_output=True,timeout=45)
    if (p.returncode != 0) != fail or p.returncode not in (0,1,2):
        raise RuntimeError((args,p.returncode,p.stderr[:300]))
    return p.stdout

def sha(b):
    return hashlib.sha256(b).hexdigest()

vocab = run('vocabulary')
words = [s.encode() for s in json.loads(vocab)['words']]
result = dict(dictionary_sha256=sha(vocab.replace(b'\r\n',b'\n')),cases={},skipped=[])
with tempfile.TemporaryDirectory() as d:
    root = Path(d)
    named = Path('native/universal/named.vay')
    bom = root/'bom.vay'
    bom.write_bytes(b'\xef\xbb\xbf'+named.read_text().replace('Invoice','\u0641\u0627\u06a9\u062a\u0648\u0631').replace('\n','\r\n').encode())
    files = sorted(Path('examples').glob('*.vay'))+sorted(Path('native/universal').glob('*.vay'))+[bom]
    for i,src in enumerate(files):
        b = src.read_bytes()
        dst = root/str(i)
        if subprocess.run([compiler,'check',src],capture_output=True,timeout=20).returncode:
            if src in (named,bom) or src.name=='music.vay':
                raise AssertionError(src)
            result['skipped'].append(src.name)
            continue
        stats = result['cases'][src.name] = dict(source=len(b),sha256=sha(b))
        for cmd,ext in [('tokens','.vnt'),('pack','.vnb')]:
            encoded = dst.with_suffix(ext)
            run(cmd,src,encoded)
            stats[cmd] = encoded.stat().st_size
            if cmd=='tokens':
                header,length,checksum,*ids = encoded.read_bytes().split()
                assert header==b'VNT1' and int(length)==len(b)
                assert b''.join(bytes([x]) if x<256 else words[x-256] for x in map(int,ids))==b
            plain = root/'copy.vay'
            run('unpack',encoded,plain)
            assert plain.read_bytes()==b
            run('unpack',encoded,plain,fail=True)
            assert plain.read_bytes()==b
            plain.unlink()
            if src==named:
                assert run('analyze',encoded)==run('analyze',src)
                app = root/(cmd+'.exe')
                run('build-native',encoded,app,'windows-x64')
                subprocess.run([app,'--smoke'],check=True,timeout=10,capture_output=True)
                raw = encoded.read_bytes()
                broken = [raw[:4],raw[:-1],raw+b' 999',raw[:5]+b'999999999999999999'+raw[6:],raw[:2]+b'X'+raw[3:],raw[:12]+b'\xff\xff',raw[:-1]+bytes([raw[-1]^1])]
                for data in broken:
                    encoded.write_bytes(data)
                    run('unpack',encoded,plain,fail=True)
                    assert not plain.exists()
    assert len(result['cases'])>=10
print(json.dumps(result,indent=2))
