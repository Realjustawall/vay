# Native migration dependency and risk review

The 102-section [tracker](ultimate.csv) supplements the existing 180-section matrix. Its rows cover top-level objectives. Section-level implementation and verification are incomplete.

```mermaid
flowchart LR
    Source[VAY input] --> Direct[Direct C++ frontend]
    Direct --> Names[Named operands]
    Names --> Rows[Existing checked form rows]
    Rows --> Events[C event lowering]
    Events --> GCC[MinGW GCC and Windows event host]
    Events --> Zig[Zig cc]
    Zig --> GTK[GTK 3 and Linux ABI]
    Zig --> JNI[Android ABI and JNI]
    JNI --> APK[Android framework and SDK tools]
    Direct --> Canvas[Desktop Canvas runtime]
    Canvas --> Desktop[Windows API and DirectShow]
    Studio --> Pin[Locked stable compiler]
    Studio --> Experimental[Opt-in compiler]
    Experimental --> Direct
```

The direct path still uses external compilers and generated C or C++. The tracked VAY tree at 2b8f62f includes 163 mjs files. Legacy tool and test dependencies require separate audit before retirement. The named form lowering shares row IDs with numeric inputs. Slot ordering, initialization and generated events must remain synchronized across backends. Android JNI source generation alone cannot establish Android runtime parity. Desktop Canvas and the general mobile renderer remain separate work.

See [named operand evidence](named.md) for tests and the narrow parser comparison. Compiler language selection remains open. Run full-build comparisons, check diagnostics on malformed named expressions and validate application-specific calls on each target before promotion. For rollback use the preserved stable compiler and ordinary build command.
