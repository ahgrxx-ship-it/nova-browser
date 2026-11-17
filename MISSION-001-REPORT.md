# NOVA Browser — Mission 001 Report

**Date:** 2026-11-17
**Repository:** `nova-browser/`
**Mission:** Audit the v0.2 scaffold, verify market and technical claims, improve the product/engineering documents, make only safe Rust-foundation changes, validate what the environment allows, and define Mission 002.
**Status:** Complete except for Rust compilation/testing, which is blocked by the missing toolchain.

> **Bottom line:** the repository is now an honest, evidence-backed foundation. It is still not a browser. The recommended next step is a timeboxed CEF feasibility spike on a provisioned Windows build environment, not a Chromium fork.

## 1. Confirmed location

- **Project root:** `nova-browser/`
- **Contents:** `Cargo.toml`, `README.md`, eight supporting Markdown documents, `.gitignore`, and `src/` with 15 Rust files.
- **Version control:** not a Git repository. Git 2.56.0 is installed, but no `.git` directory exists.
- **Backup of the pre-edit state:** `<temp-dir>/nova-audit-backup-20261117-065830`
- No files outside this project were modified. No other NOVA folder was created.

## 2. Repository audit

### 2.1 What exists

| Area | Files | Actual state |
|---|---|---|
| Package | `Cargo.toml` | Package `nova-browser` 0.2.0, edition 2021, MIT metadata. Now depends only on `serde`. |
| Entry points | `src/main.rs`, `src/lib.rs` | Prints a scaffold notice; exports the library modules. No GUI. |
| Browser boundary | `src/browser/engine.rs` | A `BrowserEngine` trait with `engine_name()` only. No engine adapter. |
| Navigation | `src/browser/navigation.rs` | `NavigationTarget::parse` trims input, rejects empty/control-character values. Not a URL parser. |
| Profiles | `src/browser/profile.rs` | `ProfileId` validates 1–64 ASCII alphanumeric/`-`/`_`. Not a profile store. |
| Tabs | `src/tabs/state.rs`, `manager.rs` | Activity enum, five protection-adjacent flags, eligibility check, in-memory insert/list. |
| Resources | `src/resources/policy.rs`, `metrics.rs` | Pure pressure-to-action policy; a three-field memory snapshot. |
| Security | `src/security/mod.rs` | A written principle only. No security boundary. |
| Diagnostics | `src/diagnostics/mod.rs` | Documentation placeholder. No measurement code. |

### 2.2 What does not exist

- Browser engine, renderer, networking, GPU composition, or JavaScript runtime.
- Desktop GUI, tab strip, address bar, menus, or permission prompts.
- Session store, crash recovery, installer, updater, or code signing.
- Compatibility suite, benchmark harness, or any benchmark result.
- Extension support of any kind.

### 2.3 Behavioral audit of the scaffold

- `TabState` models only `has_unsaved_form_data`, `is_playing_audio`, and `has_active_download`.
- `eligible_for_suspension()` returns true only for `Background` tabs with all three flags false. It does not suspend anything.
- `action_for_background_tab()` returns `ConsiderSuspension` for an eligible tab under `Elevated` or `Critical` pressure. It is a pure function with no engine or OS access.
- `TabManager` supports insert, list, length, and emptiness. It has no removal, active-tab selection, ordering changes, or state transitions.
- `MemorySnapshot` keeps working set, private bytes, and GPU memory separate. This matches the benchmark rule against misleading totals.
- `NovaConfig` defaults to `Balanced` and `progressive_restore = true`.

The scaffold is internally coherent, but it is a policy sketch. It does not execute any browser behavior.

### 2.4 Environment audit

| Item | Result |
|---|---|
| OS | Windows 11 Home |
| RAM | 8 GB |
| Free disk | about 25.3 GB |
| Rust / Cargo | **not installed** (absent from `PATH` and `%USERPROFILE%\.cargo\bin`) |
| CMake, MSVC, Visual Studio Build Tools, depot_tools | absent |
| Python | 3.11.9 |
| Git | 2.56.0 |

A Chromium source build is not possible here. Chromium's Windows build documentation requires at least 8 GB RAM (16+ GB recommended), 100 GB free disk, Visual Studio 2026, and the Windows SDK.

### 2.5 Documentation audit before the rewrite

The original documents were directionally reasonable but contained:

- Market claims without sources, dates, or methodology.
- A $500K–$1M Chromium-fork estimate with no traceable origin.
- No testable requirement IDs.
- No explicit engine decision, no security threat model, and no benchmark protocol.
- Status text that could be read as implying more implementation than existed.

These were rewritten rather than patched, because the gaps were structural.

## 3. Files created and modified

### 3.1 Created

| File | Purpose |
|---|---|
| `MISSION-001-REPORT.md` | This report. |

No other project files were created. The pre-edit backup lives outside the repository.

### 3.2 Modified

| File | Change |
|---|---|
| `Cargo.toml` | Removed unused `serde_json`, `thiserror`, and `tempfile`; kept `serde` with `derive`. |
| `src/browser/profile.rs` | Added 4 boundary tests (valid ID, 64-byte limit, empty/oversized, unsafe characters). |
| `src/browser/navigation.rs` | Added 2 tests (whitespace trimming, control-character rejection). |
| `src/tabs/state.rs` | Expanded protection tests; added an all-non-background-states eligibility test. |
| `src/tabs/manager.rs` | Added tests for empty state and insertion order; kept duplicate-ID rejection. |
| `src/resources/policy.rs` | Added critical-pressure protection and active-tab tests. |
| `src/config.rs` | Added a default-configuration test. |
| `src/resources/metrics.rs` | Added metric-separation and unknown-GPU tests. |
| `MARKET_RESEARCH.md` | Replaced with an evidence review: claim audit, competitor profiles, technical findings, source register. |
| `USER_PAIN_POINTS.md` | Replaced with a 12-entry register separating technical mechanisms, preferences, and mixed themes. |
| `PRODUCT_REQUIREMENTS.md` | Replaced with testable requirements, priorities, acceptance criteria, release gates, and traceability. |
| `ARCHITECTURE.md` | Replaced with ADR-0001: CEF spike, Rust policy layer, native shell, alternatives, security boundaries, decision gates. |
| `ROADMAP.md` | Replaced with ten phases, dependencies, exit criteria, critical path, and honest status. |
| `SECURITY.md` | Expanded with a threat model, non-negotiable controls, update obligations, and a release checklist. |
| `BENCHMARKS.md` | Expanded with metric definitions, reference environments, workloads, protocol, reporting template, and anti-patterns. |
| `README.md` | Rewritten with honest status, architecture summary, documentation index, validation status, and roadmap. |
| `AI_HANDOFF.md` | Rewritten as the Mission 002 handoff with tasks, acceptance criteria, guardrails, and owner questions. |

### 3.3 Rust test inventory

- Baseline: **7 tests** (navigation 2, policy 1, manager 1, state 3).
- Current: **21 tests** (navigation 4, profile 4, config 1, metrics 2, policy 3, manager 3, state 4).
- The data model was deliberately not expanded. Full media, call, screen-share, pinned, notification, device, and DevTools protection flags belong to Phase 3, where they can be driven by real engine signals instead of guessed booleans.

## 4. Market findings

### 4.1 The supplied RAM figures

The 15-tab values (Chrome 5,737 MB; Edge 4,653 MB; Firefox 4,755 MB; Brave 3,329 MB; Opera 6,141 MB; Thorium 3,101 MB) match a MakeUseOf article published **2025-08-13**.

- The article reports a fresh restart, extensions disabled, PowerShell measurement, and three averaged readings.
- It does **not** disclose the exact hardware, Windows build, browser versions, 15 sites, measurement counter, shared-memory handling, GPU inclusion, or variance.
- The values are partially verified as a published test but are **not comparable enough** to rank browsers in general.

### 4.2 Competitor resource features are already standard

- **Chrome:** Memory Saver with Moderate/Balanced/Maximum levels; protects active audio/video and calls, screen sharing, notifications, active downloads, partially filled forms, pinned tabs, and connected USB/Bluetooth devices; Energy Saver and Preload Pages.
- **Edge:** Sleeping Tabs and a performance detector. Microsoft's 2022 vendor claim of up to about 85% memory and 99% CPU savings per sleeping tab is not an independent, reproducible result.
- **Firefox:** Tab Unloading is a last-resort crash-avoidance mechanism triggered near critical memory. It uses the OS memory notification and commit space, unloads in LRU order, protects audio, picture-in-picture, pinned, and WebRTC tabs, and restores scroll/form state.
- **Brave:** Shields on by default with per-site controls, plus Memory Saver and Energy Saver.
- **Opera GX:** RAM, CPU, and network limiters, plus integrated gaming/communication features.
- **Safari:** Apple-only; vendor battery/performance claims are from Apple-controlled tests on Apple hardware, sometimes with prerelease software.
- **Thorium:** niche Chromium fork; the reported memory value lacks build and settings disclosure.

**Implication:** tab suspension is not a differentiator by itself. NOVA's plausible differentiation is the combination of a fast native shell, a conservative and explainable lifecycle policy, progressive restore, transparent metrics, and a clean interface without promotions.

### 4.3 Firefox's measurement lesson

Mozilla reported that average browser memory **increased** after tab unloading shipped, because sessions that would previously have crashed now survived. This is survivorship bias. NOVA must evaluate crash rate, OOM events, session survival, reload frequency, and input latency alongside memory, or it will optimize the wrong number.

### 4.4 Engine and update economics

- Chrome moved to a **two-week stable release cycle** starting with Chrome 153 in September 2026; Extended Stable remains eight weeks.
- Open Web Advocacy estimates roughly **$1B annually** to maintain and advance Chromium, and **hundreds of millions to low billions annually** for a hard fork. These are estimates with different scopes, not invoices.
- CEF tracks Chromium milestones but may lag security releases. An embedder still needs a monitoring, rebuild, test, sign, and rollback process.
- CEF extension support is limited: Alloy-style blocks `chrome://extensions`; a windowed Chrome-style CEF browser can load that page, but that is not full Chrome Web Store parity.
- Codec and DRM support depend on the CEF build configuration and licensing; a specific build was not validated in this mission.

## 5. Claims that remain unverified

| Claim | Status | Why |
|---|---|---|
| Chromium-fork maintenance costs $500K–$1M per year | **Unverified** | No traceable source or scope. Published estimates are much higher and refer to different scopes. |
| The supplied RAM figures prove one browser is lighter than another | **Not comparable** | One machine, undisclosed sites/versions/metrics, no shared-memory or GPU treatment. |
| NOVA uses less memory or starts faster than Chrome/Edge | **No evidence** | No NOVA build or benchmark exists. |
| NOVA supports Chrome extensions | **No evidence** | No extension target, engine, or test. |
| NOVA is more private or more secure | **No evidence** | No network audit, threat-model implementation, or security review of a build. |
| A specific CEF build supports required codecs and Widevine | **Not tested** | Build configuration and licensing were not validated. |
| CEF's security-release lag is acceptable | **Not measured** | No CEF build or advisory timeline was analyzed. |
| Users will pay for / prefer a clean, native, memory-aware browser | **Hypothesis** | Requires user research; review-site sentiment is not representative. |
| Rust makes the browser faster or lighter | **False as stated** | Rust is the policy layer, not the engine; language choice alone does not determine browser performance. |
| Any vendor "up to X%" savings claim applies to NOVA | **Not transferable** | Vendor methods are not independent and workloads differ. |

All 67 requirements in `PRODUCT_REQUIREMENTS.md` are marked **Proposed**; none is verified.

## 6. Recommended engine architecture

ADR-0001 in `ARCHITECTURE.md` records a staged strategy:

1. **CEF for a timeboxed Phase 1 spike.** Use a pinned binary distribution and a minimal windowed browser to generate real evidence.
2. **Rust for coordination and policy.** Tab state machine, session journal, progressive-restore scheduler, pressure policy, settings, diagnostics. Rust does not render pages, implement networking, or replace Chromium internals.
3. **Native Windows shell for browser chrome.** WinUI 3/Windows App SDK first, with Win32 + Direct2D as the fallback. Do not put the tab strip or address bar in a second web runtime for the alpha.
4. **No full Chromium fork.** A thin fork is a later option only with a funded build and security-update capability.
5. **Evidence-gated product decision.** CEF becomes the product engine only if the spike passes the gates for environment, browsing, security, compatibility, performance, update viability, and product fit.

**Why CEF first:** it is the cheapest credible way to obtain a real renderer, Chromium compatibility, and a multi-process model without committing to a multi-year fork. **Why not commit to CEF now:** extension limits, media/DRM uncertainty, update lag, and native-shell composition are unresolved.

**Security position:** sandboxing and Site Isolation are non-negotiable. A benchmark obtained by disabling either is invalid and will not be shipped.

## 7. Risks

| Risk | Likelihood | Impact | Mitigation |
|---|---|---|---|
| CEF cannot meet the extension target | Medium–high | High | Choose the extension target before building; test early; if full parity is P0, require a funded thin fork or re-scope. |
| Media/DRM support is missing or unlicensed | Medium | High | Test codecs and Widevine in the spike; document licensing; make no claim until verified. |
| CEF security releases lag Chromium | Medium | High | Monitor advisories; maintain a rebuild/emergency-patch path; set an update SLA. |
| Two-week upstream cadence outpaces the team | High | High | Do not ship publicly without staffing and an update pipeline. |
| Native shell + CEF composition fails (airspace, IME, accessibility) | Medium | Medium–high | Prototype WinUI 3 and Win32/Direct2D early; treat OSR as a measured fallback. |
| Rust/C++ FFI defects | Medium | Medium | Narrow C ABI, no panics across FFI, bounded queues, contract tests, fuzzing. |
| Memory savings are smaller than expected | High | Medium | Compete on responsiveness, restore quality, and transparency, not one memory number. |
| Build environment is insufficient | High | Medium | Provision a dedicated 16–32 GB workstation or CI with 200 GB+ free disk, with permission. |
| Product becomes "another Chromium clone with a memory saver" | Medium | High | Validate the combined experience with users and publish measured differences. |
| Session/state loss during suspension | Medium | High | Protect forms/media/downloads, freeze before discard, atomic journal, no direct process kill. |

## 8. Validation results

### 8.1 What ran

| Check | Result | Evidence |
|---|---|---|
| `cargo fmt --check` | **Not run** | `cargo` is not installed (`PATH` and `%USERPROFILE%\.cargo\bin` checked). |
| `cargo test` | **Not run** | Same. |
| `cargo check` | **Not run** | Same. |
| `Cargo.toml` parse | **Pass** | Python 3.11 `tomllib` parsed the manifest; only `serde` is declared; no dev-dependencies remain. |
| Removed-dependency scan | **Pass** | No references to `serde_json`, `thiserror`, or `tempfile` in `src/`; they were unused in the original source too. |
| Local Markdown links | **Pass** | All 9 Markdown files checked; every local link resolves. |
| Markdown fragment anchors | **Pass** | All 3 local fragment links resolve to existing headings. |
| Requirement ID consistency | **Pass** | 67 IDs defined; 31 referenced across documents; no unknown IDs; every defined ID appears outside the requirements document. |
| Rust static review | **Pass by inspection** | All 15 files read; modules, imports, tests, and types are consistent. This is **not** a compile result. |
| Git status | **No repository** | `.git` is absent; changes are uncommitted and no diff review is possible. |
| Backup integrity | **Pass** | Pre-edit backup exists at the stated temp path. |

### 8.2 What this means

- The documentation is internally consistent and link-clean.
- The Rust changes are plausible but **not proven to compile or pass tests**.
- No performance, security, compatibility, or privacy claim is validated.
- Phase 0 remains **in progress** until the Rust baseline passes and the project is under version control.

## 9. Remaining work

### 9.1 To close Phase 0

1. Install a Rust stable toolchain **with owner permission**, or use a machine that has one.
2. Run `cargo fmt --check`, `cargo test`, and `cargo check`; fix any failures.
3. Initialize Git **with owner permission**; commit the foundation with a reviewable history.
4. Add a `LICENSE` file containing the MIT text referenced by `Cargo.toml` and `README.md`.
5. Optionally add `CONTRIBUTING.md`, a CI workflow for the Rust checks, and a `docs/adr/` index if the project wants ADRs separate from `ARCHITECTURE.md`.
6. Record the toolchain versions and the exact commands in the README validation section.

### 9.2 To start Phase 1

1. Provision a Windows build environment: Rust, Visual Studio 2026 with Desktop C++, Windows SDK, CMake, Ninja, and network access for pinned CEF artifacts.
2. Provide a 16–32 GB RAM machine or CI runner with 200 GB+ free SSD space for any source build.
3. Obtain owner decisions on extension target, DRM requirement, native UI framework, and update ownership.
4. Download and run the official CEF sample; record versions and build configuration.
5. Create the isolated spike and execute the gates in `ARCHITECTURE.md`.

### 9.3 Documentation gaps deliberately left open

- No fabricated benchmark numbers were inserted.
- No vendor quote or cost figure was invented.
- No extension, DRM, or update claim was made without evidence.
- No owner decision (extension target, DRM, UI framework, security staffing) was presumed.

## 10. Mission 002

**Mission:** Phase 1 CEF feasibility spike and build-environment provisioning.

**Objective:** Produce evidence for the product engine decision. Do not build the full browser and do not start a Chromium fork.

**Required outputs**

1. A provisioned, documented Windows build environment and a passing Rust baseline.
2. A pinned CEF binary distribution and a running official sample.
3. An isolated minimal spike browser: one native window, tabs, address bar, back/forward/reload, downloads, permissions, local test page, clean profile outside the source tree.
4. Verified sandboxing and Site Isolation with controlled tests, not flag inspection.
5. A compatibility matrix covering search, news, web mail, video, documents, checkout, conferencing, maps, PDF, and downloads.
6. Codec/DRM findings and an explicit extension-target test.
7. Startup, memory, tab-switch, and 10/25/50-tab restore baselines against Chrome and Edge on the same machine and workload.
8. A CEF security-release-lag assessment and an update runbook.
9. Native-shell composition findings: resize, snap, multi-monitor, DPI, IME, focus, screen reader, high contrast, airspace.
10. `ENGINE-SPIKE.md` and **ADR-0002**: CEF as product engine, thin fork, or re-scope.

**Acceptance criteria**

- The existing scaffold passes `cargo fmt --check`, `cargo test`, and `cargo check`, or the exact failure is documented.
- Sandbox and Site Isolation are verified active; if not, the mission stops and reports.
- No security mechanism is disabled to obtain a result.
- No performance result is invented or presented without method and raw data.
- Extension and media/DRM gaps are documented rather than hand-waved.
- The update path is credible, or public distribution is explicitly rejected.
- ADR-0002 records the decision and its trade-offs.

**Guardrails:** no Chromium fork, no global installs without permission, no modification of existing browsers, no personal profiles or secrets in the repository, no destructive commands, no claims of a working browser.

**First action:** ask the owner for permission to provision the toolchain and build environment, then run the Rust checks before any engine work.

## Mission 001 definition of done

| Criterion | Status |
|---|---|
| Project location confirmed and audited | Done |
| Market and technical claims verified or labeled | Done |
| Product requirements testable and traced | Done |
| Engine architecture decision recorded | Done |
| Security and benchmark plans written | Done |
| Safe Rust changes made, no data-model guesswork | Done |
| Unused dependencies removed | Done |
| Static documentation and manifest checks | Done |
| Rust format/test/check baseline | **Blocked — toolchain absent** |
| Git history and reviewable diff | **Blocked — no repository** |
| Final report delivered | Done |
