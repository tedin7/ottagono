# Security Policy

## Reporting a Vulnerability

Please report vulnerabilities privately via GitHub Security Advisories (`https://github.com/tedin7/ottagono/security/advisories/new`).

## Security Model

- Direct GitHub REST v3 communication (`api.github.com`) with zero third-party proxy servers and zero telemetry.
- Fine-grained or Classic PATs are stored `0600` inside Android's per-app FBE sandbox; OAuth Device Flow (RFC 8628) runs secretlessly with user-supplied `client_id`.
- `ottagono_core` declares `caps: []` (pure JSON/diff/Markdown parsing).
