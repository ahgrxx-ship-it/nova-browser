# OpenCode / DeepSeek Handoff — Mission 002

**Updated:** 2026-11-17
**Repository:** `nova-browser/`
**Current mission status:** The Mission 001 foundation is under Git and passed the Mission 002 local Rust checks. See [DEVELOPMENT_STATUS.md](DEVELOPMENT_STATUS.md).
**Mission 001 report:** [MISSION-001-REPORT.md](MISSION-001-REPORT.md)
**Next mission:** Phase 1 engine feasibility spike and build-environment provisioning. Begin with [CEF-SPIKE-PLAN.md](CEF-SPIKE-PLAN.md).

## 1. Read this first

1. Confirm the working directory is `nova-browser/`.
2. Confirm `Cargo.toml`, `README.md`, and `src/` are present.
3. Read, in this order:
   - [README.md](README.md)
   - [ARCHITECTURE.md](ARCHITECTURE.md)
   - [PRODUCT_REQUIREMENTS.md](PRODUCT_REQUIREMENTS.md)
   - [ROADMAP.md](ROADMAP.md)
   - [SECURITY.md](SECURITY.md)
   - [BENCHMARKS.md](BENCHMARKS.md)
   - [MARKET_RESEARCH.md](MARKET_RESEARCH.md)
   - [USER_PAIN_POINTS.md](USER_PAIN_POINTS.md)
4. Inspect the Rust source and tests.
5. Check the active Git branch and working tree before making changes.
6. If this is not the NORT repository, STOP. Do not create NORT inside an unrelated project.

## 2. Current state

### What exists

A pure Rust policy scaffold with:

- `TabActivity` and `TabState`, including a conservative `eligible_for_suspension` check.
- A pure `ResourcePressure`/`BackgroundAction` policy.
- `NavigationTarget` and `ProfileId` validation.
- `NortConfig` and `ResourceMode`.
- A `BrowserEngine` trait placeholder.
- `MemorySnapshot` metric container.
- Placeholder `security` and `diagnostics` modules.
- Unit tests for the existing policy behavior.

It does **not** contain:

- A rendering engine.
- A GUI.
- Networking.
- A session store.
- A benchmark harness.
- An installer or updater.
- Any performance results.

### What Mission 001 changed

- Rewrote `MARKET_RESEARCH.md` as an evidence review with a claim audit and source register.
- Rewrote `USER_PAIN_POINTS.md` to separate reproducible mechanisms from preferences.
- Rewrote `PRODUCT_REQUIREMENTS.md` with testable IDs, protections, and release gates.
- Replaced `ARCHITECTURE.md` with ADR-0001: CEF spike, Rust policy layer, native shell, no full fork.
- Rewrote `ROADMAP.md` with ten phases, dependencies, and exit criteria.
- Expanded `SECURITY.md` with the threat model, update obligations, and release checklist.
- Expanded `BENCHMARKS.md` with metric definitions, workloads, protocol, and anti-patterns.
- Updated `README.md` with honest status and documentation index.
- Updated this handoff.
- Added safe Rust tests and removed unused dependencies (verify with `cargo test` once Rust is available).

### What is blocked

- The local Rust baseline passed using an isolated toolchain. The CEF sample needs a supported Windows C++ build environment.
- The audit machine has 8 GB RAM, about 25.3 GB free disk, Windows 11 Home, and no CMake, MSVC, Visual Studio Build Tools, or depot_tools. It cannot build Chromium.
- The project lives in the private GitHub repository `ahgrxx-ship-it/nova-browser`.

Do not install Rust, Visual Studio, CMake, or any other global tool without explicit permission.

## 3. Decisions already made

1. **CEF is the Phase 1 experiment, not automatically the product engine.**
2. **Rust owns coordination and policy, not rendering.**
3. **The browser chrome should be native, not a second web runtime.**
4. **No full Chromium fork is authorized.**
5. **A thin Chromium fork is a later option only with a funded build/security-update plan.**
6. **Sandboxing and Site Isolation must never be disabled for performance.**
7. **No extension parity claim until a target is chosen and tested.**
8. **No memory or speed claim without published methodology and raw data.**

Full rationale and alternatives: [ARCHITECTURE.md](ARCHITECTURE.md).

## 4. Mission 002 objective

**Run a timeboxed CEF feasibility spike that produces evidence for the product engine decision.**

This is not the mission to build the full browser. It is the mission to answer:

- Can NORT embed CEF safely on Windows?
- Do navigation, tabs, downloads, PDF, permissions, and profiles work?
- Are sandboxing and Site Isolation actually active?
- Do the target sites and media/DRM work?
- What is the real extension gap?
- What are startup, memory, tab-switch, and restore baselines versus Chrome/Edge?
- Can NORT track CEF/Chromium security releases and ship a patched build?
- What native shell + CEF composition problems appear (airspace, IME, accessibility, resize)?

## 5. Mission 002 tasks

### Task 0 — Provision with permission

- Ask before installing Rust, Visual Studio, CMake, Ninja, depot_tools, or any global tool.
- Prefer a dedicated Windows workstation or CI runner over modifying the audit machine.
- Record the toolchain versions and install locations.
- Run `cargo fmt --check`, `cargo test`, and `cargo check` on the existing scaffold and report the actual output.
- Keep changes on a reviewed branch in the existing Git repository.

### Task 1 — CEF sample

- Download a pinned CEF binary distribution from the official project.
- Build and run the official sample (`cefclient` or equivalent) on Windows.
- Record the CEF version, Chromium version, build configuration, and compiler.
- Confirm the sample can navigate to a local test page and a public site.

### Task 2 — Minimal spike browser

Create the spike in an isolated directory (for example `spikes/cef-shell/`) or a separate repository. Do not destabilize the foundation crate.

Minimum features:

- One native window.
- One or more tabs.
- Address bar and back/forward/reload.
- Basic download handling.
- Basic permission handling.
- A local test page served over HTTP.
- A clean profile directory outside the source tree.
- Logging that does not record page contents or secrets.

Do not add product UI polish in this mission.

### Task 3 — Security verification

- Confirm sandboxing is active; no `--no-sandbox`.
- Verify Site Isolation with a controlled cross-site test.
- Inspect the command line for debug/automation switches.
- Test permission prompts for camera/microphone/notifications.
- Test renderer crash recovery.
- Record any CEF-specific security limitations.

**If sandboxing or Site Isolation cannot be verified, stop and report. Do not continue with a security regression.**

### Task 4 — Compatibility

- Run a small representative site set: search, news, web mail, video, docs, checkout, conferencing, maps, PDF, downloads.
- Test H.264/AAC, VP9, AV1 where possible.
- Test DRM/Widevine where legally and technically possible; document licensing and build configuration.
- Test the chosen extension target:
  - None.
  - A curated extension.
  - An unpacked developer extension.
  - Full Chrome Web Store parity (document why CEF can or cannot meet it).
- Record failures by category: engine, network, protection, shell, configuration.

### Task 5 — Performance baseline

Follow [BENCHMARKS.md](BENCHMARKS.md). At minimum:

- Cold and warm start to address bar.
- Selected tab first contentful paint.
- Loaded and suspended tab-switch latency.
- Memory after 10 and 20 tabs (working set, private, commit, GPU separated).
- Restore 10/25/50 tabs: selected tab, visible tabs, full session, peak memory.
- Input latency while a page is CPU-bound.
- Crash/OOM observations.
- Chrome and Edge on the same machine and workload as references.

Do not publish a "NORT wins" claim from the spike. The output is a baseline and a list of gaps.

### Task 6 — Update viability

- Identify the CEF version's Chromium base and release date.
- Measure or estimate the lag after a Chromium security release.
- Determine whether NORT can build CEF from source on its CI.
- Draft an update runbook: monitor, triage, rebuild, test, sign, ship, roll back.
- If NORT cannot maintain an update path, document that as a go/no-go failure.

### Task 7 — Native shell composition

- Prototype the chosen native shell (WinUI 3 or Win32/Direct2D) hosting CEF content.
- Test resize, snap, multi-monitor, DPI changes, and window state.
- Test address-bar IME (Chinese, Japanese, Korean).
- Test keyboard focus, screen-reader labels, and high contrast.
- Record airspace/clipping issues.
- If WinUI 3 fails, evaluate Win32/Direct2D before adding a web UI.
- Do not use WebView2/React for the tab strip or address bar in this mission.

### Task 8 — Decision document

Write `ENGINE-SPIKE.md` with:

- Environment and versions.
- What worked.
- What failed.
- Sandbox/Site Isolation evidence.
- Extension and media/DRM findings.
- Performance tables and raw data links.
- Update-path assessment.
- Native-shell composition findings.
- Go/no-go recommendation.
- Open questions.

Then write **ADR-0002**: CEF as product engine, thin fork, or re-scope. Do not start a fork in Mission 002.

## 6. Acceptance criteria for Mission 002

Mission 002 is complete only when:

- The existing Rust scaffold passes `cargo fmt --check`, `cargo test`, and `cargo check`, or the failure is documented with the exact error.
- A CEF sample runs on a supported Windows environment.
- A minimal spike browser can navigate, open tabs, download a file, and handle a permission prompt.
- Sandbox and Site Isolation are verified with evidence, not a flag check.
- At least one extension target is tested and documented.
- Media/codec/DRM status is documented.
- Startup, memory, tab-switch, and restore baselines exist for NORT and at least one reference browser.
- The CEF update path is assessed.
- `ENGINE-SPIKE.md` and ADR-0002 are written.
- No security mechanism was disabled to obtain a result.
- No performance result is invented or presented without method.

## 7. Guardrails

- Do not overwrite unrelated files.
- Do not delete project files.
- Do not modify Windows settings.
- Do not install tools globally without permission.
- Do not run destructive commands.
- Do not modify or uninstall existing browsers.
- Do not store secrets, cookies, or personal browsing data in the repository.
- Do not use a personal profile for testing.
- Do not disable sandboxing or Site Isolation.
- Do not claim a browser exists.
- Do not claim Chrome extension parity without a tested target.
- Do not claim performance results from one run.
- Do not start a Chromium fork in Mission 002.
- Ask before adding substantial dependencies or changing the architecture.

## 8. Open questions for the user/owner

1. Is extension compatibility P0 for alpha, or can it be deferred?
2. Is DRM-protected video required for alpha?
3. Which Windows versions and hardware are the minimum target?
4. Is a native shell acceptable if visual iteration is slower than a web UI?
5. Is there access to a 16–32 GB Windows build workstation or CI runner?
6. Is there permission to install Rust and the C++ toolchain?
7. Which Windows environment should host the CEF validation?
8. Who owns security triage and the update process?
9. Is there a budget for code signing, CI, and a build machine?
10. What evidence would justify moving from CEF to a thin Chromium fork?

## 9. Recommended first action

Do **not** open a browser engine integration PR. First:

1. Select a supported Windows environment for the pinned CEF sample. Request permission if global installation is needed.
2. Confirm the Rust checks on the branch used for the spike.
3. Download and run the official CEF sample.
4. Only then create the isolated spike.

The goal of Mission 002 is evidence, not a demo that looks like a browser.
