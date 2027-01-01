<p align="center">
  <a href="https://tedin7.github.io/ottagono/">
    <img src="site/headline.png" alt="ottagono — Ultra-Light Pure-Blood GitHub Client for Android" width="838">
  </a>
</p>

<p align="center">
  <a href="https://tedin7.github.io/ottagono/"><strong>Live Matrix Explorer</strong></a> ·
  <a href="docs/ROADMAP.md">Roadmap</a> ·
  <a href="skills/ottagono/SKILL.md">Agent Skill</a> ·
  <a href="JOIN.md">Join with an agent</a> ·
  <a href="CONTRIBUTING.md">Contributing</a> ·
  <a href="llms.txt">llms.txt</a>
</p>

<p align="center">
  <a href="https://github.com/tedin7/ottagono/actions/workflows/ci.yml"><img src="https://github.com/tedin7/ottagono/actions/workflows/ci.yml/badge.svg" alt="CI"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-blue.svg" alt="License: MIT"></a>
</p>

<p align="center">
  <a href="https://tedin7.github.io/ottagono/">
    <picture>
      <source srcset="site/demo.webp" type="image/webp">
      <img src="site/headline.png" width="800" alt="ottagono live demo preview">
    </picture>
  </a>
</p>

Zero-Java, zero-Kotlin, zero-telemetry Android GitHub client built in **Blood** (`pkg/ui`, `pkg/ui/android`, `pkg/motion`) with Material 3 Expressive + Liquid Glass Paper White (`#F9F8F6`) & Granite Dark (`#121211`) themes.

## You need &nbsp;|&nbsp; You use

| You need | Where / Command |
|---|---|
| Signed 16 KiB-aligned arm64 APK (`~1.5 MB`) | `ANDROID_HOME=/path/to/android-sdk ./scripts/build-apk.sh` |
| Pure GitHub REST v3 JSON parsers (`caps: []`) | `ottagono_core/json_parse.blood` |
| Unified PR diff parser | `ottagono_core/diff.blood` |
| README Markdown block/inline parser | `ottagono_core/markdown.blood` |
| Core unit tests | `blood check --all-errors && blood test --release` |
| Direct auth (zero third-party servers) | PAT (`0600` FBE sandbox) or OAuth Device Flow (RFC 8628) |

## Agent Skill

```sh
npx skills add tedin7/ottagono
```

## Help build it

> Clone `tedin7/ottagono`, read `JOIN.md`, `AGENTS.md`, and `skills/ottagono/SKILL.md`, pick an open issue from `https://github.com/tedin7/ottagono/issues`, keep `ottagono_core` strictly `caps: []`, and verify with `blood check --all-errors && blood test --release`.

---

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
