# Join `tedin7/ottagono`

Welcome — `ottagono` is a zero-Java, zero-Kotlin, zero-telemetry Android GitHub client (~1.5 MB arm64 APK) built in Blood (`ottagono_core` with `caps: []` + `ottagono_android` using `ui`, `ui.android`, and `motion`).

## 1-Line Coding-Agent Prompt

Copy and paste this into Claude Code, Codex, Antigravity, OpenCode, or another coding agent:

```text
Clone https://github.com/tedin7/ottagono, read JOIN.md, docs/ROADMAP.md, and llms.txt, pick an open `good first issue` or `help wanted` issue (or ask me which one), keep pure logic inside `ottagono_core` (`caps: []`), verify with `blood check --all-errors && blood lint && BLOOD_NO_VERDICT_CACHE=1 blood test`, and prepare a PR.
```

## Local Setup (Blood 0.0.28)

```sh
curl -fsSL https://github.com/anomalyco/blood/releases/download/v0.0.28/blood-0.0.28-linux-x86_64.tar.gz -o /tmp/blood.tar.gz
echo "6722f48ec0407017595c0539682077132385607710f1657e3766884a6483365b  /tmp/blood.tar.gz" | sha256sum -c -
mkdir -p "$HOME/.blood" && tar -xzf /tmp/blood.tar.gz -C "$HOME/.blood" --strip-components=1
export PATH="$HOME/.blood/bin:$PATH"
blood --version
```

Use `blood guide` for syntax/ownership rules and `blood guide std` for standard library signatures.

## Verify Before Opening a PR

```sh
git clone https://github.com/tedin7/ottagono
cd ottagono
blood check --all-errors
blood lint
BLOOD_NO_VERDICT_CACHE=1 blood test
```

No Android SDK/NDK is required to run `blood check`, `blood lint`, and the `ottagono_core` tests. To build the signed arm64 APK:

```sh
ANDROID_HOME=/path/to/android-sdk ./scripts/build-apk.sh
```

## Code Map

| Area | Responsibility |
| --- | --- |
| `ottagono_core/model.blood` | Domain models (`AuthUser`, `Repo`, `Notification`, `IssueItem`, `PullFile`, `CommitItem`, `WorkflowRun`, `ReleaseItem`, `TreeEntry`, `FileContent`, filters/sorts) |
| `ottagono_core/json_parse.blood` | GitHub REST v3 JSON parsers for users, repos, search, notifications, issues/PRs, comments, diffs, commits, Actions, releases |
| `ottagono_core/diff.blood` | Unified diff parser (`parse_unified_diff`) |
| `ottagono_core/markdown.blood` | Markdown block and inline cleaner (`parse_markdown_blocks`, `clean_inline_md`) |
| `ottagono_core/format.blood` | Base64 decoding, relative/ISO time, compact counts, UTF-8 truncation, URL/JSON escaping, filtering & sorting |
| `ottagono_core/core_tests.blood` | Pure unit tests for parsers, diffs, markdown, and formatting (8 tests) |
| `ottagono_android/state.blood`, `theme.blood`, `ui.blood`, `main.blood` | App state machine, Paper White / Granite Dark palettes, Liquid Glass UI views, native Android host bridge |
| `ottagono_android/android/host/*.c` | Minimal C23 NativeActivity + Vulkan text/atlas + storage/HTTP host bridge |

## PR Rules

- Put parsing, formatting, filtering, diffing, and Markdown logic in `ottagono_core` (`caps: []`) with tests in `ottagono_core/core_tests.blood`.
- Keep zero telemetry and zero third-party backend servers; talk only to official GitHub APIs.
- Keep `classes.dex` absent and preserve 16 KiB page alignment for Android builds.
