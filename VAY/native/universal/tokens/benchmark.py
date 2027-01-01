"""Count authored source after native numerical kernel equivalence checks."""
import hashlib
import json
import operator
import platform
from pathlib import Path
import statistics
import subprocess
import sys
import tempfile

import tiktoken

HERE = Path(__file__).resolve().parent
TASKS = [
    ("total", "price", "*", "quantity", operator.mul),
    ("balance", "credit", "-", "debit", operator.sub),
    ("sum", "left", "+", "right", operator.add),
    ("speed", "distance", "/", "time", operator.truediv),
]
GRID = (0, 1, 2, 3, 5, 10, 23, 49, 99, 100)
VAY_ADAPTER = """
double run(double a, double b) {
    double v[3];
    if (vay_init_v1(v,3) || vay_event_v1(v,3,0,a) ||
        vay_event_v1(v,3,1,b) || vay_event_v1(v,3,2,0)) exit(2);
    return v[2];
}
"""
DRIVER = """
int main(void) {
    double a, b;
    while (scanf("%lf %lf", &a, &b) == 2)
        printf("%.17g\\n", run(a, b));
    return 0;
}
"""


def execute(*args, data=""):
    return subprocess.run(args, input=data, check=True, stdout=subprocess.PIPE,
                          text=True, timeout=60).stdout


def sources(name, a, op, b):
    expr = f"{a} {op} {b}"
    function = f"double {name}(double {a}, double {b}) {{\n    return {expr};\n}}\n"
    return {
        "VAY": f"@A.Form{{{name}={a}{op}{b}}}\n",
        "VAY named": (f'@A.\nInput{{{a}=0}}\nInput{{{b}=0}}\nLet{{{name}=0}}\n'
                f'On{{"Calculate",{name}={expr}}}\n'),
        "C": function,
        "C++": function,
        "Python": f"def {name}({a}, {b}):\n    return {expr}\n",
    }


def verify(compiler, root, task, src):
    name, a, op, b, oracle = task
    pairs = [(x, y) for x in GRID for y in GRID if op != "/" or y]
    data = "".join(f"{x} {y}\n" for x, y in pairs)
    expected = [oracle(x, y) for x, y in pairs]
    module = {}
    exec(compile(src["Python"], name, "exec"), module)
    outputs = {"Python": [module[name](x, y) for x, y in pairs]}
    source = root / "main.vay"
    for lang in ("VAY", "VAY named", "C", "C++"):
        path = root / ("check.cpp" if lang == "C++" else "check.c")
        exe = root / "check.exe"
        if lang.startswith("VAY"):
            source.write_bytes(src[lang].encode())
            generated = root / f"{name}{len(lang)}.c"
            proc = subprocess.run([compiler, "build-native", source, generated, "android-jni-source"],
                                  capture_output=True, timeout=60, text=True)
            if proc.returncode or "fallback=disabled" not in proc.stderr:
                raise RuntimeError(proc.stderr)
            body = f'#include "{generated.name}"\n' + VAY_ADAPTER
        else:
            body = src[lang] + f"#define run {name}\n"
        path.write_text("#include <stdio.h>\n#include <stdlib.h>\n" + body + DRIVER)
        execute("g++" if lang == "C++" else "gcc", path, "-o", exe)
        outputs[lang] = list(map(float, execute(exe, data=data).split()))
    for language, actual in outputs.items():
        if actual != expected:
            raise ValueError((name, language, actual, expected))
    return len(expected)


def reduction(vay, baseline):
    return round(100 * (1 - vay / baseline), 3)


def main(compiler, destination):
    encoders = [tiktoken.get_encoding(key) for key in ("cl100k_base", "o200k_base")]
    rows = []
    with tempfile.TemporaryDirectory() as directory:
        for task in TASKS:
            name, a, op, b, _ = task
            prompt = (f"Compute {name} = {a} {op} {b} with double precision for "
                      "integer operands from 0 to 100. Exclude zero divisors.")
            src = sources(*task[:-1])
            tested = verify(compiler, Path(directory), task, src)
            rows.append(dict(task=name, requirement=prompt, source=src,
                             passing_vectors_per_language=tested))
    results = {}
    for encoder in encoders:
        counts = []
        for row in rows:
            tokens = {lang: len(encoder.encode(text)) for lang, text in row["source"].items()}
            counts.append(dict(task=row["task"], source_tokens=tokens,
                               requirement_tokens=len(encoder.encode(row["requirement"])),
                               reduction_pct={lang: reduction(tokens["VAY"], count)
                                              for lang, count in tokens.items() if lang != "VAY"}))
        totals = {lang: sum(r["source_tokens"][lang] for r in counts) for lang in src}
        summary = {}
        for lang in ("VAY named", "C", "C++", "Python"):
            values = [r["reduction_pct"][lang] for r in counts]
            summary[lang] = dict(aggregate=reduction(totals["VAY"], totals[lang]),
                                 median=statistics.median(values), best=max(values),
                                 worst=min(values))
        results[encoder.name] = dict(tasks=counts, total_source_tokens=totals,
                                     reduction_pct=summary)
    evidence = dict(
        compiler_sha256=hashlib.sha256(compiler.read_bytes()).hexdigest(),
        python=platform.python_version(), tiktoken=tiktoken.__version__,
        host=[platform.system(), platform.machine()],
        toolchains={tool: execute(tool, "-dumpfullversion").strip() for tool in ("gcc","g++")},
        target="android-jni-source executed as host C", corpus=rows, results=results,
        unmeasured=dict.fromkeys("model_generated_source api_docs initial_prompt retrieved_context "
                                 "tools diagnostics corrections regeneration completion "
                                 "generation_success correction_attempts visual_parity".split()))
    destination.write_bytes((json.dumps(evidence, indent=2) + "\n").encode())
    print(json.dumps({k: v["total_source_tokens"] for k, v in results.items()}))


if __name__ == "__main__":
    main(Path(sys.argv[1]).resolve(), Path(sys.argv[2]) if len(sys.argv) > 2 else HERE / "results.json")
