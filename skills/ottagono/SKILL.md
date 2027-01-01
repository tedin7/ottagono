---
name: ottagono
description: Ultra-light pure-Blood GitHub client for Android (~1.5 MB signed arm64 APK, zero classes.dex, zero telemetry) with pure caps: [] core (ottagono_core) for GitHub REST v3 JSON parsing, unified PR diffs, Markdown rendering, and ETag 304 caching.
---

# ottagono

Workspace containing two Blood packages:
- **`ottagono_core`** (`caps: []`, pure): GitHub REST v3 JSON parsers (`json_parse.blood`), unified diff parser (`diff.blood`), Markdown parser (`markdown.blood`), formatting/filtering (`format.blood`), domain models (`model.blood`).
- **`ottagono_android`**: Native Android Vulkan UI (`pkg/ui`, `pkg/ui/android`, `pkg/motion`) with Paper White (`#F9F8F6`) and Granite Dark (`#121211`) themes and zero `classes.dex`.

## Build & Test

```sh
# Pure core checks & tests
blood check --all-errors
blood test --release

# Signed 16 KiB-aligned arm64 Android APK (requires Android SDK/NDK r27+)
ANDROID_HOME=/path/to/android-sdk ./scripts/build-apk.sh
```

Run `blood map --sig` inside `ottagono_core/` to inspect exported signatures before editing.

## Guardrails

- Keep `ottagono_core` strictly `caps: []` with zero FFI and zero Java/Kotlin dependencies.
- Keep zero telemetry and zero third-party auth servers (PAT in `0600` sandbox or RFC 8628 OAuth Device Flow).
