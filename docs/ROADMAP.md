# Roadmap — `ottagono`

## What it does today (`v0.2.0`)

`ottagono` is an ultra-lightweight (~1.5 MB signed arm64 APK, zero `classes.dex`, zero telemetry) GitHub client for Android written in Blood (workspace `ottagono_core` + `ottagono_android`):

- **Pure core (`ottagono_core`, `caps: []`):**
  - GitHub REST v3 JSON parsers (`json_parse.blood`) for users, repos, search, notifications, issues/PRs, comments, PR files, commits, Actions runs/jobs, releases, and errors.
  - Unified diff parser (`diff.blood`), Markdown block/inline parser (`markdown.blood`), Base64 decoding, relative time formatting, UTF-8 safe truncation, URL/JSON escaping, and repo/notification filtering & sorting (`format.blood`).
- **Android app (`ottagono_android`):**
  - Paper White (`#F9F8F6`) and Granite Dark (`#121211`) Liquid Glass themes (`theme.blood`).
  - Direct auth: Fine-grained/Classic PAT stored `0600` in app FBE sandbox, secretless OAuth Device Flow (RFC 8628), and public explorer mode.
  - Automatic ETag (`If-None-Match`) disk caching (`304 Not Modified` = 0 API quota consumed).
  - Home & quota dashboard, Inbox (filter + Mark Read / Mark All Read), Repositories/Explore/User Profiles, Android deep links (`https://github.com/...`), README Markdown viewer, numbered Code/File browser, Issues/PRs (create, comment, close/reopen, approve & squash-merge, unified diff viewer), Commits, GitHub Actions CI inspection + re-run, and Releases.
- **Verification:** `8` unit tests in `ottagono_core/core_tests.blood` passing under Blood `0.0.28` (`check`, `lint`, `test`).

## How we're expanding it

### Near-term

- **Expanded `ottagono_core` parser & edge-case tests:** Grow `core_tests.blood` with realistic GitHub API fixtures covering rate-limit error payloads, empty diffs, multi-hunk unified diffs, nested Markdown lists/fenced code blocks, and Unicode/emoji repo descriptions.
- **Richer Markdown rendering:** Improve `ottagono_core/markdown.blood` support for tables, task-list checkboxes (`- [x]`), blockquotes, and clickable inline links/code spans while staying bounded and allocation-light.
- **PR review actions & diff navigation:** Add Request Changes / Comment review submission, hunk collapse/expand, and side-by-side or wrapped long-line options in the diff viewer.

### Medium-term

- **Pagination & large-repo browsing:** Support GitHub `Link` header cursor pagination across issues, PRs, commits, notifications, and repository lists.
- **Offline cache management & repo actions:** Add cache size display / clear-cache button, branch/tag switcher in the code browser, and release asset download links.
- **Reproducible F-Droid packaging metadata:** Add reproducible-build documentation and metadata templates matching the existing `fdroid` focus (zero proprietary SDKs, zero GMS, zero telemetry).

### Longer-term

- **Optional syntax highlighting:** Lightweight token-based colorization in `ottagono_core` for common languages in the numbered source viewer.
- **GitHub Enterprise / custom API host:** Allow configurable API base URL while keeping strict HTTPS and per-host token isolation.
