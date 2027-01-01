# Ottagono — Ultra-Light GitHub Client for Android (Pure Blood)

[![CI](https://github.com/tedin7/ottagono/actions/workflows/ci.yml/badge.svg)](https://github.com/tedin7/ottagono/actions/workflows/ci.yml)

[Roadmap](docs/ROADMAP.md) · [Join with an agent](JOIN.md) · [Contributing](CONTRIBUTING.md) · [llms.txt](llms.txt)

Zero-Java, zero-Kotlin, zero-telemetry Android GitHub client built in **Blood `0.0.23`** (`pkg/ui`, `pkg/ui/android`, `pkg/motion`) with Material 3 Expressive + Liquid Glass Paper White (`#F9F8F6`) & Granite Dark (`#121211`) themes.

## Highlights

- **~1.5 MB signed arm64 APK** (zero `classes.dex`, 16 KiB page-aligned, zero background services) vs. ~120 MB disk / ~233 MB live RAM / 3 background services for the official app.
- **100% Official GitHub REST v3 API** (`api.github.com`) with automatic **ETag (`If-None-Match`) disk caching** (`304 Not Modified` = 0 API quota consumed, instant offline startup).
- **Direct Authentication (Zero Third-Party Servers):**
  - 1-Tap Personal Access Token (Fine-grained or Classic PAT) stored `0600` inside Android's per-app FBE sandbox.
  - Secretless **OAuth Device Flow** (RFC 8628, bring-your-own OAuth App `client_id`).
  - Instant Public Profile Explorer mode without login.
- **Full Developer Workflow:**
  - **Home & Quota Dashboard** (profile, pinned favorite repos, stars, unread inbox, CI summary, live API rate-limit telemetry).
  - **Inbox** (filter Unread/All/PRs/Issues, tap through to threads, 1-tap Mark Read & **Mark All Read**).
  - **Repositories, Explore & User Profiles** (All/Mine/Private/Starred/Explore filters, smart jump to `owner/repo` or `@username`, curated topics, global search, and tap any `@author` to browse their full profile & public repos).
  - **Android Deep Links (`https://github.com/...`)**: open any GitHub repo, issue, PR, commit, file, Actions, release, or user profile link from anywhere on your phone directly inside Ottagono.
  - **Repository & PR Detail**: Base64 README Markdown renderer, interactive Code/File browser with numbered source viewer, Star/Unstar & Pin to Home, Issues & Pull Requests (create new issue, comments, reply, close/reopen, **Approve & Squash-Merge PR**, and **color-coded Unified Diff viewer** with line numbers), Commits with full diffs, **GitHub Actions CI** (jobs inspection + 1-tap Re-run), and Releases.

## Build from Source

Requires Blood `0.0.23+`, Android SDK/NDK r27+, `aapt2`, `zipalign`, `apksigner`, and `keytool`:

```sh
ANDROID_HOME=/path/to/android-sdk ./scripts/build-apk.sh
```

Output: `dist/ottagono-arm64-release.apk` (16 KiB aligned, signed v3, zero `classes.dex`).

## Independent Project & Disclosure

Ottagono is an independent open-source MIT project and is not affiliated with GitHub, Inc. or the Blood project. Built with AI coding assistance.
