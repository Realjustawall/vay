# Named form values and arithmetic events

This migration branch extends the existing direct compiler. See [named.vay](named.vay) for a complete example.

```vay
@A.Input{price=15,"Price"}Input{qty=3}
Let{total=0}Show{total,"Total"}
On{"Calculate",total=price*qty}
B{qty,1,0}
```

Input declares a numeric slot and an editable field with an optional label. Let declares a slot without a widget. Each declaration takes the next positional index. Integer initializers retain the existing range from -2147483647 to 2147483647. Input values and arithmetic use the existing floating point event ABI.

Show displays an existing slot with an optional label. On creates one button. Clicking it evaluates a single binary operation (+, -, *, /) on two registered values and writes the result to an existing slot. Errors retain the previous value. Expressions do not run automatically. References can be names or numeric indices, including in V, C and B. A numeric reference is an index, never an immediate.

Names are case sensitive, consist of up to 64 ASCII letters, digits or underscores, and cannot start with a digit. Declare each name once before use. No names are injected into generated source. The parser resolves identifiers to existing row operands. No new runtime or UI template is required.

Run `vay analyze native/universal/named.vay` for JSON describing form slots, initializers, row kinds, labels, source byte offsets and operand indices before optimization. Other program families are rejected. The original diagnose schema stays unchanged.

## Implementation decision and evidence

The baseline uses C++17 for the compiler, C and C++ for platform hosts and a mix of direct assembly and generated C for compiled programs. The migration continues to use these hosts. Changing the compiler implementation language would require duplicating the parser, row and canvas semantics, Windows tooling and error reporting.

[parse_probe.c](parse_probe.c) compares two allocation-free integer parsers. Compile it separately with gcc -std=c11 and g++ -std=c++17, both with -O2 -s -static. The input is 4,194,304 conversions. Five alternating runs on Windows x64 yielded these process clock values in milliseconds.

| Parser | Runs | Median | Executable bytes |
| --- | --- | ---: | ---: |
| C checked accumulation | 33,34,35,36,37 | 35 | 16384 |
| C++ from_chars | 25,27,27,26,28 | 27 | 16896 |

Both returned -2097116348416. This is a parser microbenchmark only. C++ from_chars removes substring construction and integrates with the current compiler. C adds manual overflow checks. A Rust implementation could enforce stronger ownership and borrowing, with extra ABI and build work for existing C++ internals. No Rust toolchain was available on this host. Rust, hybrid FFI, memory and startup comparisons remain open. The choice to retain C++ here is provisional. The compiler grew from 621568 to 624128 bytes including the new syntax and JSON command.

## Verification

Run [verify_named.py](verify_named.py) with the new compiler from the VAY directory. Three Windows event scenarios compared positional and named native executables and the named assembly path, including overflow and division by zero. Ten malformed inputs were rejected before executable publication. Diagnostic location, JSON and JNI source generation passed. Android execution of this sample remains untested.

[verify.py](verify.py) against the preserved baseline passed 30 diagnostic comparisons, 32 executable traces and 64 invalid registers. Under WSL2 GTK 3 Xvfb, the named example built with linux-gtk-x64 returned event 4 = 45 and event 5 = 45 with no error. The second event increments quantity without recalculating the total. GPU rendering was unavailable.
