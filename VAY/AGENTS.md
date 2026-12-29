# Working on VAY

Preserve published opcode IDs and model token meanings. Add registry entries before adding parser or runtime features. Keep the canonical IR independent of React and platform adapters. Keep user text in typed operands and never evaluate it as code.

Run npm test after language changes. Cover additions through text, binary, model token validation, and the runtime entry point. Run the browser smoke test after renderer or storage changes. Update STATUS.md with measured results and actual limitations. Keep training and evaluation structures disjoint. Do not add a full model training dependency during language development.

An implementation cycle must make a real change, run the relevant tests and record evidence in STATUS.md. Keep the audit and release gates current. Preserve text, binary and model-token compatibility through new opcode IDs and document migrations for changed semantics. Synthesize typed intent through generic operators. Reject ambiguous and unsupported requirements rather than adding guessed rules. Keep application-specific data separate from the shared React runtime.

Record each proof's modeled property, assumptions and status. Retain boundary guards and treat blocked policies, unknown results and timeouts explicitly. Test effects, persistence and data preservation independently from verification. Keep benchmark fixtures separate from future training datasets. Separate compiler timing, first usable browser paint and packaging timing. Identify the measured machine and state when a target is unverified. Do not start neural training during this phase.

When editing studio instructions, preserve the stack, structure, and fuel limits and run npm test, node tools/theme-gallery.mjs, and node tests/studio-browser.mjs using the browser path documented in README.md. Run Android studio acceptance when the isolated emulator is available. Register trusted React host adapters explicitly. Do not introduce user-supplied JavaScript execution into standalone packages.
