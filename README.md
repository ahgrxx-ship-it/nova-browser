# NOVA Browser

**More speed. Less waste.**

NOVA is a Windows-first browser project focused on making modest computers (4 GB, 8 GB, and 16 GB RAM) feel fast while browsing: quick startup, immediate interface response, fluid tab switching, intelligent memory management, progressive session restore, strong web compatibility, a clean premium interface, and credible security and privacy.

> **Honest status:** this repository is an audited development foundation, not a usable browser. It does not embed Chromium, render web pages, provide a desktop GUI, or support extensions. No benchmark results exist yet. The current Rust scaffold contains policy types and tests only.

## What this repository is

- A documented product and engineering foundation for NOVA.
- A pure Rust policy scaffold: tab state, suspension eligibility, resource-pressure policy, navigation/profile validation, configuration types.
- A record of the engine decision: CEF for a timeboxed feasibility spike, Rust for coordination/policy, native shell for browser chrome, no full Chromium fork authorized.
- A benchmark and security plan designed to prevent invented performance or safety claims.

## What this repository is not

- A browser.
- A Chromium fork.
- A CEF integration.
- A performance result.
- A privacy or security guarantee.
- A promise of Chrome extension compatibility.

## Product principles

- Prioritize the active tab and user input over nonessential background work.
- Restore sessions progressively; make the selected tab usable first.
- Reduce unnecessary background work without losing user data.
- Never disable sandboxing or Site Isolation for a benchmark.
- Preserve web compatibility; do not fake web-platform features.
- Measure performance on repeatable workloads; never invent benchmark results.
- Keep the interface modern, accessible, and free of promotional clutter.
- No undisclosed telemetry; local diagnostics by default.

## Architecture summary

The proposed architecture is staged:

1. **CEF feasibility spike (Phase 1).** A minimal windowed browser used to measure navigation, rendering, downloads, permissions, sandboxing, Site Isolation, extension limits, media/DRM, startup, memory, and update viability.
2. **Rust coordination core.** Tab lifecycle, session journal, progressive-restore scheduler, resource-pressure policy, settings, and diagnostics. Rust does not render pages or replace Chromium internals.
3. **Native Windows shell.** Tab strip, address bar, menus, settings, and accessibility. The alpha should not use a second web runtime for browser chrome.
4. **Evidence-gated product decision.** CEF becomes the product engine only if the spike passes the gates. A full Chromium fork is not authorized. A thin fork is a later option only with a funded build/security-update plan.

See [ARCHITECTURE.md](ARCHITECTURE.md) for the full decision, alternatives, and consequences.

## Documentation

| Document | Purpose |
|---|---|
| [ARCHITECTURE.md](ARCHITECTURE.md) | ADR-0001: engine and shell strategy, component model, security boundaries, decision gates. |
| [PRODUCT_REQUIREMENTS.md](PRODUCT_REQUIREMENTS.md) | Testable requirements for performance, tab lifecycle, Feather Engine, restore, UI, compatibility, privacy, security, reliability, and release gates. |
| [ROADMAP.md](ROADMAP.md) | Ten phases with dependencies, exit criteria, and current status. |
| [MARKET_RESEARCH.md](MARKET_RESEARCH.md) | Evidence review, competitor analysis, claim audit, and source register. |
| [USER_PAIN_POINTS.md](USER_PAIN_POINTS.md) | Pain-point register separating technical mechanisms from preferences. |
| [SECURITY.md](SECURITY.md) | Threat model, non-negotiable controls, update obligations, and release checklist. |
| [BENCHMARKS.md](BENCHMARKS.md) | Metric definitions, workloads, protocol, reporting template, and anti-patterns. |
| [AI_HANDOFF.md](AI_HANDOFF.md) | Mission handoff, current state, guardrails, and recommended next mission. |
| [MISSION-001-REPORT.md](MISSION-001-REPORT.md) | Audit findings, claim verification, changed files, validation results, risks, and Mission 002 scope. |

## Repository layout

```text
nova-browser/
├── Cargo.toml
├── README.md
├── ARCHITECTURE.md
├── PRODUCT_REQUIREMENTS.md
├── MARKET_RESEARCH.md
├── USER_PAIN_POINTS.md
├── ROADMAP.md
├── SECURITY.md
├── BENCHMARKS.md
├── AI_HANDOFF.md
├── .gitignore
└── src/
    ├── main.rs
    ├── lib.rs
    ├── config.rs
    ├── browser/
    │   ├── mod.rs
    │   ├── engine.rs
    │   ├── navigation.rs
    │   └── profile.rs
    ├── tabs/
    │   ├── mod.rs
    │   ├── manager.rs
    │   └── state.rs
    ├── resources/
    │   ├── mod.rs
    │   ├── policy.rs
    │   └── metrics.rs
    ├── security/
    │   └── mod.rs
    └── diagnostics/
        └── mod.rs
```

## Requirements

- Rust stable toolchain (`rustup`, `cargo`, `rustc`) for the current scaffold.
- Windows 10/11 x64 is the initial target; other platforms are not validated.
- The Phase 1 CEF spike will additionally require a supported C++ toolchain, CMake, and a Chromium-capable build environment. See [ARCHITECTURE.md](ARCHITECTURE.md#7-build-ci-and-release).

## Validate locally

From the repository root:

```powershell
cargo fmt --check
cargo test
cargo check
```

These commands compile and test the Rust scaffold only. They do not validate a browser engine.

### Current validation status (2026-11-17)

- `cargo fmt --check`: **not run** — Rust is not installed on the audit machine.
- `cargo test`: **not run** — Rust is not installed.
- `cargo check`: **not run** — Rust is not installed.
- Benchmark results: **none**.
- Engine build: **not attempted**; the audit machine cannot build Chromium.
- Git repository: **not initialized**; the project has no version history yet.

Do not treat documentation as evidence of implementation. The next mission must provision a supported toolchain with permission and run the checks.

## Roadmap at a glance

0. **Foundation** — audit, requirements, architecture, security, benchmarks, Rust baseline. *In progress.*
1. **Engine feasibility spike** — CEF sample, sandbox/Site Isolation, compatibility, media/DRM, extensions, performance, update viability. *Next.*
2. **Native shell and navigation** — window, tabs, address bar, history, downloads, permissions.
3. **Tab lifecycle and session model** — state machine, crash-safe journal, restore.
4. **Feather Engine** — pressure model, freeze/discard, protections, modes.
5. **Progressive restore and startup** — selected-first restore, placeholders, budgets.
6. **Compatibility and extension gate** — site suite, media, extensions, protection.
7. **UI/UX and accessibility** — clean design, IME, screen reader, resource transparency.
8. **Security, privacy, and release engineering** — updates, signing, audits, rollback.
9. **Benchmarks and alpha** — reproducible results, signed installer, external testing.

See [ROADMAP.md](ROADMAP.md) for exit criteria and risks.

## Contributing

- Read [ARCHITECTURE.md](ARCHITECTURE.md), [SECURITY.md](SECURITY.md), and [PRODUCT_REQUIREMENTS.md](PRODUCT_REQUIREMENTS.md) before proposing engine or UI changes.
- Do not add a large dependency without justification and review.
- Do not claim a feature, performance result, or compatibility level that is not verified.
- Keep browser profiles and test credentials out of the repository.
- Report security issues privately; do not publish exploit details.

## Security

NOVA is not safe for sensitive browsing. See [SECURITY.md](SECURITY.md) for the threat model, non-negotiable controls, update requirements, and release checklist.

## License

MIT. See the package metadata in `Cargo.toml`.

## Next step

Phase 1: run the CEF feasibility spike on a supported Windows environment, measure what actually works, and record the product engine decision in ADR-0002. Do not start a Chromium fork before that evidence exists.
