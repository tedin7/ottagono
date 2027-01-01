# AGENTS.md

This is a Blood workspace (`workspace.blood` -> `ottagono_core` + `ottagono_android`).

- Run `blood guide` for syntax/laws, `blood guide std` for stdlib signatures, and `blood map --sig` for exported signatures.
- Keep `ottagono_core` strictly pure (`caps: []`).
- Never introduce `classes.dex`, Java/Kotlin, telemetry, or third-party auth relays.
- Verify core edits with `blood check --all-errors`, `blood lint`, and `blood test --release`.
