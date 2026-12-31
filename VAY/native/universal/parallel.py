"""Run inside Linux. Second argument is the directory containing qemu-user."""
from pathlib import Path
import array, json, random, struct, subprocess as sp, sys, tempfile
root, emu = map(lambda p: Path(p).resolve(), sys.argv[1:])
rng = random.Random(2)
with tempfile.TemporaryDirectory() as d:
    src = Path(d)/'words'
    for arch,machine,runner in [('x64',62,[]),('arm64',183,[emu/'qemu-aarch64']),('x86',3,[emu/'qemu-i386'])]:
        binary=root/f'sum-{arch}.elf'
        header=binary.read_bytes()
        assert header[:4]==b'\x7fELF' and header[4]==(1 if machine==3 else 2)
        assert struct.unpack_from('<H', header,18)[0]==machine
        def run(input):
            return sp.run([*runner,binary,input],capture_output=True,timeout=20)
        assert run('--smoke').returncode==0
        for n in (0,1,65535,65536,65537,196609,262145,500003):
            numbers=array.array('i',(rng.randrange(-2147483648,2147483648) for _ in range(n)))
            numbers.extend([2147483647,-2147483648] if n>262145 else [])
            src.write_bytes(numbers.tobytes())
            p=run(src)
            assert p.returncode==0,(arch,n,p.stderr)
            assert json.loads(p.stdout)==dict(count=len(numbers),sum=sum(numbers))
        src.write_bytes(b'bad')
        assert run(src).returncode==2 and run(d).returncode==2
        assert run(src.with_suffix('.missing')).returncode==3
        print(arch, len(header), '8 sums and 3 invalid inputs passed',flush=True)

