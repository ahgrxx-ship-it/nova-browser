# NOVA Roadmap

**Status:** Mission 001 baseline. No phase is complete merely because it is documented.
**Date:** 2026-11-17
**Architecture decision:** [ARCHITECTURE.md](ARCHITECTURE.md) — CEF feasibility spike first; no full Chromium fork authorized.
**Requirements:** [PRODUCT_REQUIREMENTS.md](PRODUCT_REQUIREMENTS.md).

## Current status

| Phase | Name | Status |
|---|---|---|
| 0 | Foundation | **In progress.** Documentation and architecture decision updated; Rust validation blocked because the toolchain is not installed; repository is not under Git. |
| 1 | Engine feasibility spike | Not started. |
| 2 | Native shell and navigation | Not started. |
| 3 | Tab lifecycle and session model | Not started. |
| 4 | Feather Engine | Not started. |
| 5 | Progressive restore and startup | Not started. |
| 6 | Compatibility and extension gate | Not started. |
| 7 | UI/UX and accessibility | Not started. |
| 8 | Security, privacy, and release engineering | Not started. |
| 9 | Benchmarks and alpha | Not started. |

No calendar estimates are given. Duration depends on staffing, the engine decision, and access to a Chromium-capable build environment.

## Phase 0 — Foundation

**Objective:** Establish an auditable, honest foundation before integrating an engine.

**Work**

- Audit the repository, dependencies, tests, and toolchain.
- Record the product requirements, security principles, and benchmark methodology.
- Record the engine/shell decision as an ADR.
- Improve the Rust policy scaffold only where justified.
- Establish a clean build/test baseline.
- Put the repository under version control with a reviewable history.

**Dependencies:** None.

**Exit criteria**

- All foundation documents are internally consistent and free of invented claims.
- Architecture decision and open questions are recorded.
- `cargo fmt --check`, `cargo test`, and `cargo check` pass on a supported Rust toolchain.
- The repository has a Git history and a documented contribution workflow.
- No unused dependencies or dead scaffold code remain without a documented reason.

**Current gap:** Rust is not installed on the audit machine, so the cargo checks could not run. The repository is not a Git repository. These must be closed before Phase 0 is marked complete.

## Phase 1 — Engine Feasibility Spike

**Objective:** Generate evidence for the engine decision. Do not build the product yet.

**Work**

- Provision a supported Windows development environment with permission.
- Build and run a CEF binary-distribution sample.
- Create a minimal windowed browser in an isolated spike directory or separate repository.
- Verify navigation, rendering, tabs, downloads, PDF, permissions, profiles, and crash recovery.
- Verify sandboxing and Site Isolation with controlled tests, not just flags.
- Test a representative site set, video playback, codecs, and DRM.
- Test the chosen extension target (none, curated, developer-only, or full) and document CEF limits.
- Measure startup, memory, tab switching, 20-tab workload, and restore behavior against Chrome/Edge on the same machine.
- Investigate the CEF security-release lag and the path to a patched build.
- Write `ENGINE-SPIKE.md` with raw data and a go/no-go recommendation.
- Write ADR-0002 with the product engine decision.

**Dependencies:** Phase 0; a Chromium-capable build workstation or CI; permission to install Rust/Visual Studio/CMake as needed.

**Exit criteria**

- Gates G1–G7 in [ARCHITECTURE.md](ARCHITECTURE.md#8-decision-gates) are answered with evidence.
- Sandbox and Site Isolation are verified active.
- The extension and media/DRM gaps are documented.
- The update path is credible or the project stops before public distribution.
- ADR-0002 records CEF-as-product, thin fork, or re-scope.

**Key risks**

- CEF cannot meet the extension or DRM requirement.
- The available hardware cannot support the spike or source builds.
- CEF release lag is incompatible with the security target.
- Native shell + CEF composition fails on IME, accessibility, or airspace.

## Phase 2 — Native Shell and Navigation

**Objective:** Deliver reliable basic browsing in a local prototype.

**Work**

- Native window, tab strip, address bar, navigation controls, menus, and settings shell.
- Back/forward, reload, stop, home, and URL/search handling.
- History, downloads, permission prompts, and basic profile handling.
- Keyboard shortcuts and focus management.
- Crash and error surfaces for the shell.
- Shell-only performance and memory measurements.

**Dependencies:** Phase 1 engine decision; native UI framework choice.

**Exit criteria**

- A user can open, navigate, and close a set of ordinary sites reliably.
- Downloads, PDFs, permissions, and file pickers work.
- The shell stays responsive while a page is busy.
- The shell passes an initial accessibility/IME check.
- No sandbox or Site Isolation regression.

## Phase 3 — Tab Lifecycle and Session Model

**Objective:** Implement the tab state machine and a crash-safe session journal in Rust.

**Work**

- Implement `Active`, `Recent`, `Background`, `Suspended`, `Restoring`, `Crashed`, and `Closed` states.
- Implement protection flags and eligibility rules.
- Implement atomic session persistence, schema versioning, and migration.
- Implement tab restore, crash recovery, and duplicate prevention.
- Add tests for every transition and protection condition.
- Define the event contract between Rust and the CEF host.

**Dependencies:** Phase 2; tab/navigation engine API.

**Exit criteria**

- Every state transition is tested.
- A simulated renderer crash does not kill the browser or corrupt the session.
- A simulated crash during journal write recovers the last good session.
- No tab with protected activity is suspended or discarded.
- No silent data loss in the form/session test matrix.

## Phase 4 — Feather Engine

**Objective:** Implement conservative, pressure-aware resource management.

**Work**

- Multi-signal pressure model: physical memory, commit space, working set, private bytes, GPU, CPU, input latency.
- Hysteresis, debounce, and escalation policy.
- Freeze-before-discard ordering.
- LRU and protection-aware selection.
- User modes (Feather, Balanced, Performance) and per-site/tab overrides.
- Diagnostics for decisions, memory freed, reloads, crashes, and session survival.
- Tests with synthetic pressure traces and real workloads.

**Dependencies:** Phase 3; benchmark harness; engine lifecycle APIs.

**Exit criteria**

- Active-tab priority is preserved under induced pressure.
- Protected tabs are never suspended or discarded.
- No direct process termination exists in production code.
- A pressure workload shows reduced memory pressure without a crash or reload storm.
- Diagnostics explain every automatic decision.
- The policy passes the outcome metrics in FEATHER-005.

## Phase 5 — Progressive Restore and Startup

**Objective:** Make the first tab usable quickly and restore the rest without a startup spike.

**Work**

- Selected-tab-first restore.
- Placeholder tabs with title, favicon, URL, and restore state.
- Restore budget, concurrency limits, and pressure-aware scheduling.
- Yield-to-input behavior.
- Versioned snapshot and failure recovery.
- Startup and restore instrumentation.
- User control: restore all, selected/visible only, or ask.

**Dependencies:** Phase 3; Phase 4 pressure model.

**Exit criteria**

- The selected tab is interactive before background restores begin.
- A 50-tab restore does not create an uncontrolled memory spike.
- Input remains responsive during restore.
- A failed tab does not delete the session or block other tabs.
- 10/25/50-tab restore measurements are published internally with method and raw data.

## Phase 6 — Compatibility and Extension Gate

**Objective:** Prove that NOVA is compatible enough for its chosen scope, and decide the extension target.

**Work**

- Build and run the versioned site-compatibility suite.
- Test authentication/SSO, video, web mail, banking, checkout, documents, conferencing, maps, downloads, and PDFs.
- Test codecs and DRM.
- Test protection off/standard/aggressive.
- Test the chosen extension target and document gaps.
- Triage failures as engine, network, protection, or NOVA-shell issues.
- Record the extension decision in an ADR.

**Dependencies:** Phases 2–5; stable shell and engine integration.

**Exit criteria**

- No unexplained P0 compatibility regressions.
- Media/DRM support is documented, licensed, and tested.
- The extension target is explicit in the ADR, UI, and documentation.
- If full extension parity is required and unmet, the project re-scopes or evaluates a funded thin fork.
- The compatibility suite and raw results are archived.

## Phase 7 — UI/UX and Accessibility

**Objective:** Deliver a clean, premium, accessible interface without promotional clutter.

**Work**

- Visual system, spacing, typography, themes, and density.
- Tab-strip and toolbar behavior at common window sizes and DPI scales.
- Resource-transparency panel and suspension explanations.
- Privacy/data-flow clarity.
- Keyboard navigation, screen-reader labels, high contrast, reduced motion, and 200% scaling.
- IME testing for Chinese, Japanese, and Korean.
- Usability tests for clean defaults, resource understanding, and recovery flows.

**Dependencies:** Phases 2, 4, and 5.

**Exit criteria**

- No promotional tabs, recommendation carousels, or forced feature surfaces by default.
- Core tasks are keyboard-accessible and screen-reader labeled.
- IME composition works in the address bar and forms.
- Users can answer “Why did this tab reload?” and “What is using memory?”
- Shell overhead is measured and documented.
- An accessibility audit is complete.

## Phase 8 — Security, Privacy, and Release Engineering

**Objective:** Make the browser safe and supportable before public distribution.

**Work**

- Threat model and security review.
- Sandbox/Site Isolation verification and regression tests.
- Permission model and extension security.
- Network-call audit and telemetry defaults.
- Crash reporting with scrubbing and opt-in.
- Signed builds and signed update manifests.
- Update runbook, vulnerability response, and rollback drill.
- SBOM, dependency policy, and secret scanning.
- Profile protection and data-retention policy.

**Dependencies:** Phases 1–7.

**Exit criteria**

- No known critical security defect.
- Sandbox and Site Isolation pass the release test.
- Fresh-install network capture matches the documented list.
- Crash reports contain no canary secrets.
- Signed update and rollback drill pass.
- Vulnerability-reporting channel and response targets are published.
- A public security/privacy review is completed or explicitly scoped.

## Phase 9 — Benchmarks and Alpha

**Objective:** Publish reproducible evidence and ship a limited alpha.

**Work**

- Run the full benchmark protocol from [BENCHMARKS.md](BENCHMARKS.md).
- Publish hardware, versions, workloads, metric definitions, raw data, and scripts.
- Run external alpha testing with a feedback and crash-report process.
- Fix critical defects and compatibility regressions.
- Prepare release notes, known issues, and support documentation.
- Verify installer, uninstaller, update, and rollback on clean Windows machines.

**Dependencies:** All prior phases.

**Exit criteria**

- No unresolved critical security or data-loss defects.
- Performance and reliability claims are backed by published data.
- The alpha installer is signed and per-user where possible.
- A rollback path is proven.
- Users can report bugs and security issues through documented channels.
- The team has a credible plan for the next update cycle.

## Critical path

```text
Phase 0 (foundation, Rust validation, Git)
   ↓
Phase 1 (CEF spike, security/compatibility/update evidence)
   ↓
ADR-0002 (CEF product vs thin fork vs re-scope)
   ↓
Phase 2 (native shell + navigation)
   ↓
Phase 3 (tab state + session journal)
   ↓
Phase 4 (Feather Engine) ──► Phase 5 (progressive restore)
   ↓                              ↓
Phase 6 (compatibility + extension gate)
   ↓
Phase 7 (UI/UX + accessibility)
   ↓
Phase 8 (security/privacy/release engineering)
   ↓
Phase 9 (benchmarks + alpha)
```

## What must not happen

- Do not start a full Chromium fork because CEF feels limiting before the spike measures the limit.
- Do not ship a build with sandboxing or Site Isolation disabled.
- Do not claim Chrome extension parity without a tested target.
- Do not claim a memory or speed win without a documented benchmark.
- Do not let a clean UI become an excuse for missing compatibility or security.
- Do not let a memory target justify data loss.
- Do not build the alpha on hardware that cannot reproduce the build or the benchmark.
- Do not treat Phase 0 as complete while the build/test baseline is unverified.
