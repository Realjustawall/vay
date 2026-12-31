"""Build an unsigned local Debian package for a trusted VAY GTK executable."""
import argparse
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

def package(binary, name, version, output):
    if not re.fullmatch(r'[a-z][a-z0-9-]{1,60}', name):
        raise ValueError('Expected a lowercase package name')
    if not re.fullmatch(r'[0-9]+(?:\.[0-9]+){1,3}', version):
        raise ValueError('Expected a numeric version')
    with binary.open('rb') as f:
        hdr = f.read(64)
    if hdr[:7] != b'\x7fELF\2\1\1' or hdr[16:20] != b'\2\0>\0':
        raise ValueError('Expected an x86-64 ELF executable')
    deps = subprocess.check_output(['readelf','-d',binary])
    if b'[libgtk-3.so.0]' not in deps:
        raise ValueError('Expected GTK 3 linkage')
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp) / 'root'
        for path in ['DEBIAN','usr/bin','usr/share/applications']:
            (root/path).mkdir(parents=True)
        dest = root/'usr/bin'/name
        shutil.copyfile(binary, dest)
        dest.chmod(0o755)
        (root/'DEBIAN/control').write_text(f"""Package: {name}
Version: {version}
Section: utils
Priority: optional
Architecture: amd64
Depends: libc6, libgtk-3-0t64 | libgtk-3-0, libglib2.0-0t64 | libglib2.0-0
Maintainer: Local Builder <local@localhost>
Description: {name} experimental native VAY form
""")
        (root/'usr/share/applications'/f'{name}.desktop').write_text(f"""[Desktop Entry]
Name={name}
Type=Application
Exec=/usr/bin/{name}
Terminal=false
Categories=Utility;
""")
        deb = Path(tmp)/'result.deb'
        subprocess.run(['dpkg-deb','--root-owner-group','--build',root,deb],check=True)
        with output.open('xb') as f, deb.open('rb') as src:
            shutil.copyfileobj(src, f)

if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('binary',type=Path)
    parser.add_argument('name')
    parser.add_argument('version')
    parser.add_argument('output',type=Path)
    package(**vars(parser.parse_args()))
