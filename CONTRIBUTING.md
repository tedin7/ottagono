# Contributing to `ottagono`

Thank you for contributing! `ottagono` is an independent MIT-licensed zero-Java Android GitHub client written in Blood.

## Prerequisites

- Blood `0.0.28` (`blood --version`) for checks and `ottagono_core` tests
- Android SDK/NDK r27+, `aapt2`, `zipalign`, `apksigner`, and `keytool` only when building APKs

See [JOIN.md](JOIN.md) for install commands and the 1-line coding-agent prompt.

## Development Workflow

1. Fork and create a branch from `main`.
2. Keep data parsing, formatting, diffing, and Markdown logic inside `ottagono_core` (`caps: []`).
3. Add tests in `ottagono_core/core_tests.blood` for core changes.
4. Run all checks:
   ```sh
   blood check --all-errors
   blood lint
   BLOOD_NO_VERDICT_CACHE=1 blood test
   ```
5. If touching `ottagono_android`, note whether you verified APK compilation with `./scripts/build-apk.sh` or on-device behavior.
6. Open a pull request describing the change, memory/APK-size impact if relevant, and test results.

## Conventions

- **Zero Java / zero telemetry:** Do not introduce `classes.dex`, background tracking services, or third-party servers.
- **Privacy & security:** Store tokens only inside Android's per-app sandbox (`0600`) and avoid logging secrets or API headers.
- **Bounded parsing:** Keep `max_lines` / `max_blocks` limits enforced on untrusted repository content.

## AI Assistance

AI-assisted contributions are welcome provided the author reviews the diff, confirms all checks pass, and notes any caveats clearly in the PR.
