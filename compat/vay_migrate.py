"""Offline, non-executing conversion of declarative handlers to native VAY."""
import argparse
import json
from pathlib import Path
import re
import subprocess
import tempfile

def check(ok, message):
    if not ok:
        raise ValueError(message)

def read(path):
    check(path.stat().st_size <= 4194304, f"{path}: exceeds 4 MiB")
    return path.read_text(encoding="utf-8-sig")

def instructions(path):
    s = read(path).strip()
    check(s.startswith("@A."), "Expected @A.")
    i = 3
    decoder = json.JSONDecoder()
    while i < len(s):
        m = re.compile(r"\s*([A-Za-z]+)\s*\{\s*").match(s, i)
        check(m, f"Expected instruction at offset {i}")
        op, args, i = m[1], [], m.end()
        while i < len(s) and s[i] != "}":
            val, i = decoder.raw_decode(s, i)
            check(type(val) in (str, int), f"{op}: expected scalar")
            args.append(val)
            while i < len(s) and s[i].isspace():
                i += 1
            if s[i:i+1] == "}":
                break
            check(s[i:i+1] == ",", f"{op}: missing separator")
            i += 1
            while i < len(s) and s[i].isspace():
                i += 1
            check(s[i:i+1] != "}", "Trailing comma")
        check(s[i:i+1] == "}", "Missing closing brace")
        i += 1
        yield op, args

def emit(op, *args):
    return op + "{" + ",".join(json.dumps(a, ensure_ascii=False) for a in args) + "}"

def companion(root, name, ext):
    check(isinstance(name,str) and name.endswith(ext) and name.startswith("./") and
          not any(c in name[2:] for c in "\\:"), "Expected a relative companion")
    p = (root / name).resolve(strict=True)
    check(root in p.parents, "Companion outside project")
    return p

def convert(path):
    source = list(instructions(path))
    actions, outlets, buttons, styles, errors = {}, {}, set(), [], []
    root = path.resolve().parent
    for op, args in source:
        if op in ("Bu","Ot"):
            check(len(args)==2 and all(isinstance(a,str) for a in args), "Invalid control")
            name = args[0]
            check(name not in buttons and name not in outlets, f"Duplicate control {name}")
            if op=="Bu":
                buttons.add(name)
            else:
                outlets[name] = {}
        if op not in ("Yj","Ys"):
            continue
        check(len(args)==1, "Expected one companion")
        p = companion(root,args[0],".vays" if op=="Yj" else ".vayc")
        for n, raw in enumerate(read(p).splitlines(),1):
            line = raw.strip()
            if not line or line=="!vay":
                continue
            if op=="Yj":
                if line in ("use ready outlet from ui","aw ready()"):
                    continue
                match = re.fullmatch(r'on click @([a-z][a-z0-9-]*)\s*->\s*outlet\("([a-z][a-z0-9-]*)"\)\.textContent\s*=\s*("(?:[^"\\]|\\.)*");?',line)
                if match:
                    button, outlet, text = match.groups()
                    check(button not in actions, f"Multiple handlers for {button}")
                    actions[button] = (outlet,json.loads(text))
                    continue
            else:
                match = re.fullmatch(r'(\.xny-canvas|\$[a-z][a-z0-9-]*)\s*\|\s*(p|mb|gap|fs):(\d+)(px|rem)',line)
                if match:
                    selector, prop, value, unit = match.groups()
                    px = int(value)*(16 if unit=="rem" else 1)
                    key = {"p":"padding","mb":"margin-bottom","gap":"gap","fs":"font-size"}[prop]
                    styles.append(emit("Cs","@" if selector.startswith(".") else selector[1:],"",f"{key}:{px}px"))
                    continue
            errors.append(f"{p.name}:{n}: unsupported {op} statement")
    check(not errors,"\n".join(errors))
    check(set(actions)==buttons, "Unbound control or missing button")
    check(len(outlets)<=16, "Too many states")
    for name,(outlet,text) in actions.items():
        check(outlet in outlets, f"Missing outlet {outlet}")
        outlets[outlet].setdefault(text,"v"+str(len(outlets[outlet])))
    result = ["@A."]
    for op,args in source:
        if op in ("Ys","Yj"):
            continue
        if op=="Cn":
            result.append(emit(op,*args))
            result.extend(styles)
            result.extend(emit("Iu",key,"empty","memory") for key in outlets)
        elif op=="Bu":
            outlet,text = actions[args[0]]
            result.append(emit("Ib",*args,outlet,outlets[outlet][text]))
        elif op=="Ot":
            for text,val in outlets[args[0]].items():
                result.extend((emit("Ig","div",args[0],args[0],val),emit("El","p","",text),"Ge{}"))
        elif op in ("A","Bx","Ge","El","Tx","Th","Cs","Kf","Fd"):
            result.append(emit(op,*args))
        else:
            raise ValueError(f"Unsupported instruction {op}")
    return "\n".join(result)+"\n"

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("project",type=Path)
    parser.add_argument("output",type=Path)
    parser.add_argument("--compiler",type=Path,required=True)
    args = parser.parse_args()
    try:
        check(args.output.suffix==".vay", "Expected .vay output")
        native = convert(args.project)
        with tempfile.TemporaryDirectory() as tmp:
            candidate = Path(tmp)/"converted.vay"
            candidate.write_text(native,encoding="utf-8")
            subprocess.run([str(args.compiler.resolve()),"check",str(candidate)],check=True)
        with args.output.open("x",encoding="utf-8") as out:
            out.write(native)
    except (ValueError,OSError,subprocess.CalledProcessError) as ex:
        parser.exit(1,str(ex)+"\n")

if __name__=="__main__":
    main()
