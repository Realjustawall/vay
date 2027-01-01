"""Exercise the installed Windows CLI and Android toolchain without installing an APK."""
import argparse
from pathlib import Path
import subprocess
import tempfile
import zipfile

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("compiler", type=Path)
    parser.add_argument("--scratch", type=Path)
    parser.add_argument("--jdk")
    opt = parser.parse_args()
    compiler = opt.compiler.resolve(strict=True)

    def check(*args, expect_error=None):
        cmd = [str(compiler), "android", *map(str, args)]
        if opt.jdk:
            cmd.extend(["-Jdk", opt.jdk])
        proc = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=180)
        log = proc.stdout.decode(errors="replace")
        if expect_error:
            if not proc.returncode or expect_error not in log:
                raise RuntimeError(f"Expected {expect_error!r}: {log}")
        elif proc.returncode:
            raise RuntimeError(log)
        return log

    with tempfile.TemporaryDirectory(prefix="vay android ", dir=opt.scratch) as root:
        app = Path(root) / "new project"
        src = app / "main.vay"
        out = app / "apk"
        check("new", app)
        check("new", app, expect_error="fresh output directory")
        check("build", src, out, "-Sdk", app, expect_error="Install Android SDK")
        check("pack", src, out, "-Release", expect_error="Release requires")
        if out.exists():
            raise RuntimeError("Failed preflight created build output")
        check("build", src, out, "-Package", "dev.vay.invoice")
        check("build", src, out, expect_error="fresh output directory")
        with zipfile.ZipFile(out / "form-debug.apk") as apk:
            if apk.testzip() or not apk.read("classes.dex").startswith(b"dex\n"):
                raise RuntimeError("Invalid Android package")
            for arch in ("arm64-v8a", "x86_64", "x86", "armeabi-v7a"):
                if not apk.read(f"lib/{arch}/libvayform.so").startswith(b"\x7fELF"):
                    raise RuntimeError(f"Missing native code for {arch}")
        check("pack", src, app / "single", "-Abi", "arm64-v8a")
        with zipfile.ZipFile(app / "single/form-debug.apk") as apk:
            if [p for p in apk.namelist() if p.endswith(".so")] != ["lib/arm64-v8a/libvayform.so"]:
                raise RuntimeError("Wrong single ABI package")
    print("Android CLI passed for new, build, pack, ABI selection and preflight failures")

if __name__ == "__main__":
    main()
