# NOVA Product Requirements

**Status:** Mission 001 baseline. All requirements are **Proposed** unless explicitly marked otherwise. No product requirement is verified by the current scaffold.
**Date:** 2026-11-17
**Related documents:** [MARKET_RESEARCH.md](MARKET_RESEARCH.md), [USER_PAIN_POINTS.md](USER_PAIN_POINTS.md), [ARCHITECTURE.md](ARCHITECTURE.md), [ROADMAP.md](ROADMAP.md), [BENCHMARKS.md](BENCHMARKS.md).

## 0. Conventions

### Priority

- **P0:** Release-blocking foundation. A violation blocks alpha or public use.
- **P1:** Core product behavior. Required for a credible browser.
- **P2:** Valuable enhancement. Can ship after the core is stable.
- **P3:** Later exploration. Not a near-term commitment.

### Status

- **Proposed:** Written but not implemented.
- **In progress:** Partially implemented; not yet verified.
- **Implemented:** Code exists and passes its automated tests.
- **Verified:** Implemented and validated against the acceptance criteria on the reference environment.

### Evidence labels

- **[DOC]** Supported by vendor/project documentation.
- **[MEASURED]** Measured by NOVA with a documented method.
- **[HYPOTHESIS]** Plausible but not established; requires user or technical validation.
- **[DECISION]** A product/architecture choice, not an empirical claim.

### Rules

1. No requirement may be satisfied by disabling sandboxing, Site Isolation, or web-platform behavior.
2. No performance claim may be made without a published method and raw data.
3. No user data may be destroyed to improve a memory metric.
4. A feature that cannot be explained in the UI is not ready for P1.
5. "Faster" must name the workload and the measured metric.

## 1. Product goals and non-goals

### Goals

- Make a modest Windows PC feel responsive while browsing.
- Keep the active tab and user input ahead of nonessential background work.
- Restore sessions progressively, with the selected tab usable first.
- Reduce unnecessary resource use without losing user work or breaking sites.
- Provide a clean, premium, accessible interface without promotions or forced features.
- Preserve web compatibility, sandboxing, Site Isolation, and a credible security-update process.
- Be honest about what is measured, what is estimated, and what is not supported.

### Non-goals for the foundation phase

- Building a complete browser in Mission 001.
- Integrating Chromium in Mission 001.
- Forking Chromium before an evidence-based engine decision.
- Writing a new rendering engine.
- Rewriting Blink, V8, Skia, or Chromium internals in Rust.
- Claiming Chrome Web Store extension parity before it is tested.
- Competing on a single idle-memory number.

## 2. Performance and responsiveness

### PERF-001 — Active-tab priority (P0)

**Requirement:** NOVA's own policies must never freeze, discard, throttle, or deprioritize the active tab, the tab being switched to, or the UI thread handling user input.

**Acceptance criteria:**

- With 20 background tabs and induced memory pressure, no NOVA-initiated lifecycle action targets the active or restoring-selected tab.
- Active-tab input-to-first-frame latency is no worse than the Phase 1 engine baseline by more than one 60 Hz frame (16.7 ms) at p95 on the reference machine.
- A tab switch immediately marks the target tab as active before any background policy runs.
- A test injects pressure during typing, scrolling, and tab switching and confirms no policy action against the foreground tab.

**Evidence:** [DOC] Chromium multi-process model; [HYPOTHESIS] the exact latency budget must be calibrated in Phase 1.
**Depends on:** TAB-001, TAB-003, FEATHER-001.

### PERF-002 — Startup budget (P1)

**Requirement:** Measure cold start, warm start, and session-restore startup separately, and keep the shell usable before background restore finishes.

**Acceptance criteria:**

- Cold start is measured from process creation to the address bar accepting input, median of at least 10 runs, with browser version, OS build, power plan, extensions, and profile state recorded.
- Warm start is measured after a full exit, with the same profile and workload.
- The address bar accepts input before all restored tabs are loaded.
- Provisional alpha gate: cold start to interactive address bar is no more than 15% slower than the faster of stable Chrome and Edge on the same machine and workload. A different target requires a documented ADR with evidence.
- A startup trace identifies engine initialization, profile load, extension load, and session restore as separate phases.

**Evidence:** [HYPOTHESIS] the 15% gate is a starting point, not a measured NOVA result.
**Depends on:** RESTORE-001, RESTORE-004, BENCH-001.

### PERF-003 — Memory metric integrity (P0)

**Requirement:** Every memory number NOVA displays or publishes must name its metric and must not double-count shared memory.

**Acceptance criteria:**

- Working set, private bytes, commit, shared memory, and GPU memory are recorded separately.
- The UI does not label a sum of per-process working sets as "total memory" without explaining the overlap.
- Published benchmark reports include metric definitions and raw per-process values.
- A validation script compares displayed values with OS/ETW measurements within a stated tolerance.
- No marketing claim uses an undefined "RAM usage" number.

**Evidence:** [DOC] Chromium process model; [DOC] Chrome per-tab memory display; [DOC] Firefox commit-space discussion.
**Depends on:** BENCH-002.

### PERF-004 — Tab-switch responsiveness (P1)

**Requirement:** Switching tabs must produce immediate visual feedback, and loaded tabs must not wait on background policy work.

**Acceptance criteria:**

- Tab-strip selection feedback appears within 50 ms of the input event on the reference machine.
- A loaded tab presents its first frame within 100 ms at p95.
- A suspended tab shows a placeholder or restoration state within 100 ms and reaches first content within 1.5 s at p95 on the reference network.
- A stress test with 20 tabs and active background downloads/audio does not block tab switching.
- Any measured regression is attributed to a specific phase (shell, engine, restore, policy).

**Evidence:** [HYPOTHESIS] provisional thresholds; calibrate in Phase 1.
**Depends on:** TAB-001, TAB-004, PERF-001.

### PERF-005 — Background-work containment (P1)

**Requirement:** NOVA must be able to identify and report background tabs that consume significant CPU, and must not let nonessential background work starve the active tab.

**Acceptance criteria:**

- The diagnostics layer can rank tabs by CPU and memory over a rolling window.
- A configurable CPU threshold identifies heavy background tabs; the default is set from Phase 1 measurements, not guessed.
- Protected activity (audio, video, calls, screen share, downloads, WebRTC, forms, pinned, connected devices) is excluded from containment.
- A test with a deliberately busy background page confirms the active tab remains responsive and the busy tab is reported.

**Evidence:** [DOC] Chrome/Edge/Firefox tab resource features; [HYPOTHESIS] thresholds.
**Depends on:** FEATHER-001, FEATHER-004, BENCH-002.

### PERF-006 — Energy behavior (P2)

**Requirement:** Measure energy impact on a Windows laptop and avoid claiming battery improvements without evidence.

**Acceptance criteria:**

- Idle browsing, video playback, and a mixed workload are measured with a power meter or ETW energy data on a fixed laptop.
- Brightness, network, power plan, browser versions, and workload are recorded.
- Energy Saver-like behavior never stops audio, calls, screen sharing, active downloads, or user-initiated work.
- A regression in energy use is treated as a performance defect, not a cosmetic issue.

**Evidence:** [DOC] Chrome/Edge/Brave/Safari energy features and claims; [HYPOTHESIS] NOVA's actual effect.
**Depends on:** FEATHER-003, FEATHER-007, BENCH-001.

## 3. Tab lifecycle

### TAB-001 — Explicit state machine (P0)

**Requirement:** Every tab has an explicit lifecycle state and only valid transitions are allowed.

**States:** `Active`, `Recent`, `Background`, `Suspended`, `Restoring`, `Crashed`, `Closed`.

**Acceptance criteria:**

- The state machine is implemented in the Rust coordination layer with unit tests for every allowed transition.
- Invalid transitions return an error and do not mutate state.
- A tab cannot be `Active` and `Suspended` at the same time.
- A selected tab moves to `Active` before policy evaluation.
- A closed tab cannot return to `Active` without an explicit restore action.
- State changes emit an event for UI and diagnostics.

**Evidence:** [DOC] Browser tab lifecycle concepts; [DECISION] NOVA's explicit model.
**Depends on:** TAB-002, TAB-008.

### TAB-002 — Protected activity (P0)

**Requirement:** A tab must not be suspended or discarded while it is doing user-critical work.

**Protected conditions:**

- Active or selected tab.
- Audible audio, video playback, or a call.
- Screen sharing or WebRTC conferencing.
- Picture-in-picture.
- Active download.
- Unsaved or partially filled form data where detectable.
- Pinned tab.
- Page notifications in use.
- Connected USB/Bluetooth device session where detectable.
- DevTools attached to the tab.
- An explicit "keep active" user override.

**Acceptance criteria:**

- Table-driven tests cover every protected condition.
- A tab with any protected condition is ineligible for suspension and discard.
- When detection is uncertain, the safe default is to keep the tab.
- The UI explains which protection applied.

**Evidence:** [DOC] Chrome Memory Saver protections; [DOC] Firefox tab-unloading protections.
**Depends on:** TAB-001.

### TAB-003 — Policy gating (P0)

**Requirement:** Suspension or discard requires all of: an eligible tab, a resource-pressure state, and a user-enabled policy mode. No single signal is sufficient.

**Acceptance criteria:**

- Under `Normal` pressure, no tab is suspended or discarded automatically.
- Under `Elevated` pressure, eligible background tabs may be frozen but not discarded by default.
- Under `Critical` pressure, eligible background tabs may be discarded only after the freeze stage and only if restorable.
- The active tab is never eligible.
- A user can disable automatic suspension entirely.

**Evidence:** [DOC] Firefox unloads only near critical memory; [DOC] Chrome exposes Memory Saver levels; [DECISION] NOVA's conservative default.
**Depends on:** TAB-001, TAB-002, FEATHER-002, FEATHER-003.

### TAB-004 — Freeze before discard (P1)

**Requirement:** Prefer the least destructive intervention that relieves pressure.

**Acceptance criteria:**

- The policy order is: keep running → freeze → discard → never process-kill.
- Freeze is attempted before discard for an eligible tab unless the tab is already unrecoverable or the engine cannot freeze it.
- Discard is allowed only when the tab is restorable and the user has not marked it "keep active."
- A discard decision records the reason, the pressure state, and the estimated memory freed.
- A test confirms a tab that can be frozen is not discarded on the first pressure event.

**Evidence:** [DOC] Chrome discard behavior; [DOC] Firefox unload behavior; [DECISION] NOVA's safety ordering.
**Depends on:** TAB-002, FEATHER-003.

### TAB-005 — State restoration (P1)

**Requirement:** Restoring a suspended or crashed tab must preserve as much user-visible state as the engine safely allows.

**Acceptance criteria:**

- Scroll position, form data, and navigation history are restored where the engine supports it.
- If full restoration is not possible, the tab shows a clear recovery state and the URL/title are retained.
- A test matrix covers long articles, forms, web mail, video, dashboards, and checkout flows.
- The product never claims perfect state restoration.

**Evidence:** [DOC] Firefox documents scroll/form restoration; [DOC] Chrome reloads deactivated tabs.
**Depends on:** TAB-004, TAB-006.

### TAB-006 — Crash isolation and recovery (P0)

**Requirement:** A renderer crash must not take down the browser or corrupt the session.

**Acceptance criteria:**

- A simulated renderer crash shows a recovery UI for the affected tab only.
- Other tabs remain usable.
- The session journal retains the crashed tab's URL and title.
- Reloading the crashed tab does not duplicate it.
- Repeated crashes are rate-limited and reported to diagnostics without uploading page content.

**Evidence:** [DOC] Chromium multi-process architecture; [DECISION] NOVA requirement.
**Depends on:** TAB-008, REL-002.

### TAB-007 — User visibility and control (P1)

**Requirement:** Users can see which tabs are suspended, why, and how to keep a tab active.

**Acceptance criteria:**

- Suspended tabs are visually distinct without relying on color alone.
- A tooltip or details panel states the reason and the protected status.
- The user can mark a tab or site as "keep active."
- The user can manually suspend a tab.
- A usability test confirms users can find and reverse suspension.

**Evidence:** [DOC] Chrome inactive-tab appearance and exclusion list; [DOC] Firefox `about:unloads`; [HYPOTHESIS] NOVA UI design.
**Depends on:** TAB-001, UX-005.

### TAB-008 — Durable session journal (P0)

**Requirement:** Session state must survive crashes, forced exits, and upgrades.

**Acceptance criteria:**

- The journal is written atomically (write-temp, fsync, rename or equivalent).
- A previous good snapshot is retained.
- The schema is versioned and migrations are tested.
- Simulated power loss/corruption recovers the last good session or reports a clear failure; it never silently deletes all tabs.
- The journal contains no secrets, page contents, or form values.

**Evidence:** [DECISION] NOVA reliability requirement.
**Depends on:** REL-001.

### TAB-009 — No silent data loss (P0)

**Requirement:** NOVA must not discard a tab when doing so could destroy unsaved user input.

**Acceptance criteria:**

- If unsaved form data is detected, the tab is ineligible for discard.
- If detection is uncertain, the tab is kept.
- The user can override protection only with an explicit action that explains the risk.
- A test with a partially filled form confirms the tab is not discarded.
- A crash during restore does not erase the saved session.

**Evidence:** [DOC] Chrome protects partially filled forms; [DOC] Firefox restores form data.
**Depends on:** TAB-002, TAB-005, TAB-008.

### TAB-010 — Restore priority (P0)

**Requirement:** Restore the selected tab first, then visible/recent tabs, then background tabs under a budget.

**Acceptance criteria:**

- The selected tab reaches interactive state before any background tab starts restoring.
- Visible tabs are restored before hidden tabs.
- Background restore yields to user input and navigation.
- A 50-tab session does not create an uncontrolled process/memory spike.
- The priority order is logged for diagnostics.

**Evidence:** [HYPOTHESIS] user expectation; [DECISION] NOVA restore policy.
**Depends on:** RESTORE-001, RESTORE-004.

## 4. Feather Engine

### FEATHER-001 — Multi-signal pressure detection (P1)

**Requirement:** Resource pressure is determined from multiple OS and engine signals, not a single memory percentage.

**Signals:**

- Available physical memory.
- Commit space / commit charge.
- Per-process working set and private bytes.
- GPU memory where available.
- CPU load and input latency.
- Engine-reported memory-pressure notifications where available.

**Acceptance criteria:**

- The pressure model ingests the signals above with timestamps.
- A synthetic trace can drive the model in tests.
- The model distinguishes physical-memory pressure from commit-space pressure.
- No policy action is based on a single sample.
- The model exposes its current state and reasons to diagnostics.

**Evidence:** [DOC] Firefox uses OS memory notification and commit space; [DOC] Windows QoS; [DECISION] NOVA design.
**Depends on:** BENCH-002.

### FEATHER-002 — Hysteresis and debounce (P1)

**Requirement:** Pressure policies must not oscillate between action and recovery.

**Acceptance criteria:**

- Enter and exit thresholds are separated.
- A minimum dwell time prevents rapid freeze/unfreeze cycles.
- A test feeds a noisy pressure trace and confirms no action flapping.
- Reload/freeze counts are recorded and visible in diagnostics.

**Evidence:** [HYPOTHESIS] control-system design; [DECISION] NOVA requirement.
**Depends on:** FEATHER-001.

### FEATHER-003 — Conservative escalation (P0)

**Requirement:** Escalate intervention only when pressure persists and the safer options are insufficient.

**Acceptance criteria:**

- `Normal`: no automatic action.
- `Elevated`: freeze eligible tabs; no discard by default.
- `Critical`: discard eligible, restorable tabs after freeze; protect all TAB-002 conditions.
- A sustained-pressure test confirms escalation and de-escalation.
- The policy never kills a renderer process directly.

**Evidence:** [DOC] Firefox only unloads near critical memory; [DOC] Chrome deactivation levels; [DECISION] NOVA conservative default.
**Depends on:** FEATHER-001, FEATHER-002, TAB-003, TAB-004.

### FEATHER-004 — LRU and protection ordering (P1)

**Requirement:** When intervention is required, choose the least valuable, least protected background tab first.

**Acceptance criteria:**

- Default ordering is least-recently-used.
- Protected tabs are excluded regardless of age.
- Recently active tabs are weighted more heavily than old background tabs.
- The ordering is deterministic and testable.
- The user can pin or protect a tab/site.

**Evidence:** [DOC] Firefox uses LRU and weights protected tabs; [DECISION] NOVA adaptation.
**Depends on:** TAB-002, FEATHER-003.

### FEATHER-005 — Outcome metrics (P0)

**Requirement:** The Feather Engine must be evaluated by outcomes, not only by memory freed.

**Metrics:**

- Memory pressure before/after.
- Freeze and discard counts.
- Reload count and reload latency.
- Active-tab input latency.
- Renderer crash and OOM rate.
- Session survival and restore success.
- User overrides and "keep active" usage.

**Acceptance criteria:**

- The diagnostics layer records all metrics locally.
- A benchmark report includes them alongside memory.
- A policy that reduces memory but increases crashes or reload storms fails the gate.
- No metric is uploaded without explicit consent.

**Evidence:** [DOC] Firefox's survivorship-bias lesson; [DECISION] NOVA evaluation policy.
**Depends on:** BENCH-001, BENCH-002, PRIV-002.

### FEATHER-006 — User modes (P2)

**Requirement:** Provide a small number of understandable resource modes.

**Modes:** `Feather` (most conservative), `Balanced` (default), `Performance` (prioritize speed over memory savings).

**Acceptance criteria:**

- Each mode has a plain-language description and a visible effect summary.
- Switching modes does not immediately discard tabs without warning.
- Mode behavior is covered by tests.
- The default is `Balanced`.
- No hidden "extreme" mode that violates TAB-002.

**Evidence:** [DOC] Chrome Memory Saver levels; [DOC] Opera GX resource limits; [HYPOTHESIS] NOVA mode design.
**Depends on:** FEATHER-003, UX-005.

### FEATHER-007 — No direct process termination (P0)

**Requirement:** NOVA must use supported engine lifecycle APIs, not OS process termination, to manage tabs.

**Acceptance criteria:**

- No production code calls `TerminateProcess` or equivalent on a renderer.
- Suspension/discard goes through the engine adapter.
- A code review confirms no bypass path.
- A test simulates engine API failure and confirms the policy backs off rather than killing a process.

**Evidence:** [DECISION] safety requirement; [DOC] Chromium process model.
**Depends on:** TAB-004, SEC-001.

### FEATHER-008 — Foreground application awareness (P2)

**Requirement:** Optionally reduce NOVA-owned background work when a demanding foreground application is active, without interfering with user-critical browser activity.

**Acceptance criteria:**

- Detection is local and does not inspect other applications' content.
- Audio, calls, downloads, forms, and active tabs remain protected.
- The feature is off by default until measured.
- A test confirms no interference with a full-screen game or video call.

**Evidence:** [HYPOTHESIS] user value; [DOC] Windows QoS facilities.
**Depends on:** FEATHER-003, TAB-002, PRIV-001.

## 5. Progressive restore

### RESTORE-001 — Selected tab first (P0)

**Requirement:** The selected tab is restored and interactive before background tabs.

**Acceptance criteria:**

- On a 50-tab restore, the selected tab reaches interactive state first.
- Background restoration does not block the address bar or tab strip.
- The restore scheduler yields to user input.
- The priority decision is logged.

**Evidence:** [DECISION] NOVA requirement; [HYPOTHESIS] user expectation.
**Depends on:** TAB-010, RESTORE-004.

### RESTORE-002 — Placeholder tabs (P1)

**Requirement:** Unrestored tabs appear as useful placeholders, not blank or broken tabs.

**Acceptance criteria:**

- Placeholder shows title, favicon, URL, and a restore affordance.
- Selecting a placeholder starts restoration immediately.
- A failed restore shows an error state with retry.
- Placeholder state survives a UI restart.

**Evidence:** [HYPOTHESIS] UX design; [DECISION] NOVA requirement.
**Depends on:** TAB-008, UX-007.

### RESTORE-003 — Versioned snapshot (P0)

**Requirement:** The session snapshot has an explicit schema version and a tested migration path.

**Acceptance criteria:**

- Version is stored with the snapshot.
- Migration tests cover at least the previous two schema versions.
- Unknown newer versions are not silently overwritten; the user is warned.
- Corrupt snapshots fall back to the last good copy.

**Evidence:** [DECISION] NOVA reliability requirement.
**Depends on:** TAB-008.

### RESTORE-004 — Restore budget (P1)

**Requirement:** Background restore is rate-limited and pressure-aware.

**Acceptance criteria:**

- A configurable budget limits concurrent restores.
- The budget decreases under memory pressure and increases when idle.
- The scheduler pauses when the user is typing, scrolling, or switching tabs.
- A 50-tab restore does not exceed the documented peak-memory envelope.
- The budget and its decisions are visible in diagnostics.

**Evidence:** [HYPOTHESIS] scheduling design; [DECISION] NOVA requirement.
**Depends on:** FEATHER-001, RESTORE-001.

### RESTORE-005 — Failure handling (P0)

**Requirement:** A failed tab restore must not delete the saved session or block the rest of the restore.

**Acceptance criteria:**

- A failed tab remains in the session with an error state.
- The rest of the session continues restoring.
- Retry is available.
- The snapshot is not overwritten with a partial session until the user acts or a documented recovery policy applies.

**Evidence:** [DECISION] NOVA reliability requirement.
**Depends on:** TAB-008, RESTORE-003.

### RESTORE-006 — Restore measurement (P1)

**Requirement:** Measure restore quality with defined metrics.

**Metrics:**

- Time to selected-tab interactive.
- Time to all visible tabs interactive.
- Time to full session loaded.
- Peak memory during restore.
- Input latency during restore.
- Restore failure rate.

**Acceptance criteria:**

- The harness produces these metrics for 10/25/50-tab sessions.
- Results include hardware, versions, site list, and network conditions.
- No restore claim is made without this data.

**Evidence:** [DECISION] NOVA benchmark requirement.
**Depends on:** BENCH-001, BENCH-002.

### RESTORE-007 — User control (P2)

**Requirement:** Users can choose how sessions restore.

**Options:** Restore all tabs, restore selected/visible only, ask on startup.

**Acceptance criteria:**

- The setting is discoverable and explained.
- Changing it does not delete the saved session.
- The default is progressive restore.
- The behavior is covered by tests.

**Evidence:** [HYPOTHESIS] user preference; [DECISION] NOVA default.
**Depends on:** RESTORE-001, UX-001.

## 6. Instant experience and UI

### UX-001 — Clean default surface (P0)

**Requirement:** The default browsing surface contains no promotional tabs, recommendation carousels, forced AI panels, or unsolicited feature takeovers.

**Acceptance criteria:**

- A fresh profile shows no promotional surface.
- Optional features are off by default unless they are required for basic browsing.
- A settings audit lists every default-on network or promotional feature.
- A usability test confirms the browsing surface is not obstructed.
- Enterprise-style suppression policies are not required to get a clean surface.

**Evidence:** [DOC] Edge promotional/recommendation policies; [HYPOTHESIS] user preference.
**Depends on:** PRIV-002.

### UX-002 — Native shell responsiveness (P1)

**Requirement:** The browser shell (tab strip, address bar, menus) remains responsive when web content is busy.

**Acceptance criteria:**

- Shell input feedback is within 50 ms while a page runs a CPU-heavy script.
- Opening a menu does not wait for the engine.
- A hung renderer does not freeze the shell.
- The shell's memory and startup cost are measured separately from the engine.

**Evidence:** [DECISION] architecture direction; [HYPOTHESIS] native UI benefit.
**Depends on:** ARCHITECTURE decision, PERF-001.

### UX-003 — Accessibility and IME (P0)

**Requirement:** The shell is usable with keyboard, screen readers, high contrast, scaling, and Windows IME.

**Acceptance criteria:**

- All core actions are keyboard-reachable.
- Focus order is logical and visible.
- Screen-reader labels exist for tabs, address bar, and controls.
- The UI works at 200% scaling and in high-contrast mode.
- Chinese, Japanese, and Korean IME composition works in the address bar and forms.
- An accessibility audit is completed before public beta.

**Evidence:** [DECISION] product quality requirement.
**Depends on:** UX-002.

### UX-004 — Density, themes, and layout (P2)

**Requirement:** Provide compact and comfortable density, light/dark themes, and a layout that does not sacrifice content space for decoration.

**Acceptance criteria:**

- Density and theme settings persist.
- The tab strip and toolbar remain usable at common window sizes.
- No animation blocks input or causes dropped frames.
- Reduced-motion settings are respected.
- Visual effects have a measured cost and can be disabled.

**Evidence:** [HYPOTHESIS] user preference; [DECISION] product quality.
**Depends on:** UX-002, PERF-004.

### UX-005 — Resource transparency (P1)

**Requirement:** Users can understand what NOVA is doing with resources without reading a technical manual.

**Acceptance criteria:**

- A summary shows pressure state and the reason for the current policy.
- A per-tab view shows defined metrics and protected status.
- Suspended tabs explain why they were suspended and how to keep them active.
- The UI links to a plain-language explanation of memory metrics.
- A comprehension test confirms users can answer: "Why did this tab reload?" and "What is using memory?"

**Evidence:** [DOC] Chrome per-tab memory and inactive-tab appearance; [DOC] Firefox `about:unloads`; [HYPOTHESIS] NOVA UI.
**Depends on:** PERF-003, TAB-007, FEATHER-005.

### UX-006 — Privacy clarity (P1)

**Requirement:** Privacy controls and data flows are explained in plain language.

**Acceptance criteria:**

- A "What leaves this device" view lists telemetry, crash reports, updates, and any engine/vendor services.
- Each item states whether it is on by default and how to disable it.
- Clearing history, cookies, site data, and permissions is reachable from one place.
- A task-based usability test confirms users can find these controls.

**Evidence:** [HYPOTHESIS] usability; [DECISION] privacy principle.
**Depends on:** PRIV-001, PRIV-002, PRIV-004.

### UX-007 — Error and recovery states (P1)

**Requirement:** Crashes, offline states, restore failures, and blocked downloads produce clear, actionable states.

**Acceptance criteria:**

- A crashed tab shows reload/recovery without losing the session.
- An offline page explains the state and offers retry.
- A failed restore does not produce a blank window.
- Errors avoid exposing secrets or raw internal paths.
- A test covers each error state.

**Evidence:** [DECISION] product quality requirement.
**Depends on:** TAB-006, RESTORE-005.

## 7. Compatibility

### COMP-001 — Engine behavior fidelity (P0)

**Requirement:** NOVA must not fake, remove, or selectively alter web-platform behavior to improve a benchmark.

**Acceptance criteria:**

- No UA-string spoofing to obtain a benchmark advantage.
- No disabled web features presented as performance wins.
- Engine version and build configuration are visible in diagnostics.
- Site behavior is tested against the chosen engine baseline.
- Any engine patch is documented, reviewed, and security-tested.

**Evidence:** [DOC] Chromium web platform; [DECISION] product principle.
**Depends on:** ARCHITECTURE engine decision.

### COMP-002 — Site compatibility suite (P0)

**Requirement:** Maintain a versioned compatibility suite covering real browsing tasks.

**Categories:**

- Search and news.
- Web mail and calendars.
- Video and music playback.
- Social media.
- Banking and payments.
- Shopping and checkout.
- Documents and office web apps.
- Video conferencing.
- Maps and travel.
- Authentication/SSO.
- Downloads and PDFs.
- Accessibility-sensitive sites.

**Acceptance criteria:**

- The suite has a documented pass/fail rubric.
- It runs with a clean profile and a realistic profile.
- Failures are triaged as engine, network, protection, or NOVA-shell issues.
- A release gate requires no unexplained P0 regressions.
- The suite is updated at least every release cycle.

**Evidence:** [HYPOTHESIS] required coverage; [DECISION] NOVA quality gate.
**Depends on:** COMP-001.

### COMP-003 — Protection compatibility (P1)

**Requirement:** Ad/tracker protection must be testable per site and easy to disable when it breaks functionality.

**Acceptance criteria:**

- Protection has off/standard/aggressive modes.
- A per-site override is available from the toolbar.
- The compatibility suite runs with each mode.
- Broken login, playback, checkout, and form flows are treated as release blockers for the aggressive mode.
- The UI explains when protection may have caused a breakage.

**Evidence:** [DOC] Brave Shields; [HYPOTHESIS] NOVA protection design.
**Depends on:** COMP-002, PRIV-004.

### COMP-004 — Extension target (P0 decision gate)

**Requirement:** NOVA must choose and document an extension compatibility target before making any extension promise.

**Targets:**

- **None:** no extension support in alpha.
- **Curated:** a small allowlist of tested extensions.
- **Developer:** unpacked extensions for development/testing only.
- **Full:** Chrome Web Store parity (requires a Chrome-layer engine strategy).

**Acceptance criteria:**

- The target is recorded in an ADR.
- The chosen engine is tested against the target.
- The UI and marketing use the exact target language.
- If the target is Full, the project has a credible Chromium build/update plan.
- No "supports Chrome extensions" claim is made for a lower target.

**Evidence:** [DOC] CEF Alloy extension limitation; [DOC] Chrome extension platform; [DECISION] product gate.
**Depends on:** ARCHITECTURE engine decision, SEC-004.

### COMP-005 — Media and DRM (P0)

**Requirement:** Verify codec and DRM support on the chosen engine before claiming media compatibility.

**Acceptance criteria:**

- Test H.264/AAC, VP9, AV1, and common audio codecs.
- Test YouTube, Netflix, Spotify, and a video-conference site where legally/technically possible.
- Record whether Widevine or other DRM components are present, licensed, and updatable.
- Document any missing codec or DRM with a user-facing explanation.
- Do not ship a build with an unclear codec licensing position.

**Evidence:** [HYPOTHESIS] CEF build configuration varies; [DECISION] compatibility gate.
**Depends on:** ARCHITECTURE engine decision.

### COMP-006 — Downloads, PDF, and printing (P1)

**Requirement:** Basic browser flows must work reliably.

**Acceptance criteria:**

- Downloads show progress, can be paused/cancelled, and survive a browser restart where the engine supports it.
- PDFs open and print.
- Print preview works.
- File pickers and drag-and-drop work.
- Downloaded files are treated as untrusted.

**Evidence:** [DECISION] basic browser requirement.
**Depends on:** COMP-001, SEC-001.

## 8. Privacy

### PRIV-001 — Data inventory (P0)

**Requirement:** Document what NOVA stores, where, for how long, and whether it leaves the device.

**Acceptance criteria:**

- A public data inventory covers history, cookies, cache, session journal, settings, diagnostics, crash reports, and update metadata.
- Each item states its location and retention.
- Profile data is stored outside the source tree and excluded from version control.
- Secrets are never stored in plaintext.

**Evidence:** [DECISION] privacy principle.
**Depends on:** SEC-003.

### PRIV-002 — No undisclosed telemetry (P0)

**Requirement:** NOVA does not send telemetry, analytics, or usage data without clear disclosure and explicit opt-in.

**Acceptance criteria:**

- A fresh install makes no analytics/telemetry request.
- A network capture of a fresh install is reviewed and documented.
- Any opt-in telemetry has a plain-language description and a visible off switch.
- Crash reports are opt-in and scrubbed.
- Engine/vendor services that make network calls are enumerated and disabled where nonessential.

**Evidence:** [DOC] Browser telemetry/privacy concerns; [DECISION] NOVA principle.
**Depends on:** PRIV-001, PRIV-004, PRIV-005.

### PRIV-003 — User controls (P1)

**Requirement:** Users can understand and control history, cookies, site data, permissions, and privacy settings.

**Acceptance criteria:**

- One place to clear history, cookies, cache, and site data.
- Per-site permission controls are reachable from the page.
- The effect of each control is explained.
- A task-based usability test is completed before beta.

**Evidence:** [HYPOTHESIS] usability; [DECISION] product requirement.
**Depends on:** UX-006.

### PRIV-004 — Network-call audit (P0)

**Requirement:** Enumerate and review every network call made by the shell and engine that is not initiated by the user's page.

**Acceptance criteria:**

- A documented list covers update checks, safe browsing, variations, crash reporting, sync, and any vendor service.
- Nonessential calls are disabled by default.
- Required calls are explained in the UI.
- A packet capture verifies the list for a fresh install and a normal browsing session.
- No page content or browsing history is sent to a NOVA-operated service without consent.

**Evidence:** [DECISION] privacy/security requirement; [DOC] Chromium-based engines can contact vendor services.
**Depends on:** ARCHITECTURE engine decision.

### PRIV-005 — Crash-report scrubbing (P1)

**Requirement:** Crash reports must not contain page contents, URLs, form values, passwords, tokens, or other secrets.

**Acceptance criteria:**

- Crash reporting is opt-in.
- A scrubbing layer removes URLs, form data, and known secret patterns.
- A test injects canary secrets and confirms they are absent from the report.
- The user can inspect what will be sent before consenting.

**Evidence:** [DECISION] privacy/security requirement.
**Depends on:** REL-002, SEC-003.

## 9. Security

### SEC-001 — Sandbox and Site Isolation (P0)

**Requirement:** Preserve the engine's sandbox and Site Isolation. Never disable them for performance.

**Acceptance criteria:**

- The engine runs with sandboxing enabled on Windows.
- Site Isolation is enabled and verified with a process-model test.
- No NOVA flag or setting disables either mechanism.
- A security review confirms the browser process does not expose unsafe IPC.
- Renderer, GPU, network, and utility processes run at the appropriate privilege level.

**Evidence:** [DOC] Chromium process model and Site Isolation; [DOC] CEF supports Chromium's process architecture when configured correctly (must be verified in the spike).
**Depends on:** ARCHITECTURE engine decision.

### SEC-002 — Security-update process (P0)

**Requirement:** Establish a documented process for tracking and shipping engine security updates before public release.

**Acceptance criteria:**

- A pinned engine/CEF version is recorded in the build manifest.
- Chromium/CEF security advisories are monitored.
- A critical vulnerability has a documented triage, rebuild, test, and release path.
- The process is rehearsed at least once before beta.
- The two-week Chrome cadence is accounted for in staffing and CI.
- Users receive signed updates with version notes.

**Evidence:** [DOC] Chrome two-week release cycle; [DOC] Chromium build requirements; [DECISION] NOVA release requirement.
**Depends on:** OPS-003, SEC-006.

### SEC-003 — Secrets and cryptography (P0)

**Requirement:** Do not store passwords or tokens in plaintext, and do not invent cryptographic primitives.

**Acceptance criteria:**

- Use OS/engine credential facilities or reviewed libraries.
- No custom encryption, password manager, or random-number generator.
- Secrets are excluded from logs, crash reports, and diagnostics.
- A code review and secret scan are part of the release checklist.
- Profile data is protected with the platform's user-bound mechanisms where available.

**Evidence:** [DECISION] security principle.
**Depends on:** PRIV-001, PRIV-005.

### SEC-004 — Extension security (P0 if extensions are enabled)

**Requirement:** Extensions are treated as untrusted code with explicit permissions and a controlled installation path.

**Acceptance criteria:**

- Extension install sources are documented and restricted to the chosen target.
- Permissions are displayed and reviewed.
- No silent sideloading.
- Extensions cannot disable sandboxing or Site Isolation.
- An extension can be disabled/removed without leaving the browser in a broken state.
- A security review covers the extension API surface.

**Evidence:** [DOC] Chrome extension model; [DOC] CEF extension limitations; [DECISION] security requirement.
**Depends on:** COMP-004, SEC-001.

### SEC-005 — Dependency and supply-chain control (P0)

**Requirement:** Third-party dependencies are pinned, reviewed, and auditable.

**Acceptance criteria:**

- Lockfile is committed.
- Dependency updates are reviewed and tested.
- A software bill of materials (SBOM) is generated for release builds.
- No unreviewed binary blobs in the source tree.
- Build artifacts are reproducible or at least provenance-recorded.
- Unused dependencies are removed.

**Evidence:** [DECISION] engineering requirement.
**Depends on:** OPS-002.

### SEC-006 — Release signing and updates (P0)

**Requirement:** Release binaries and updates are signed and verified.

**Acceptance criteria:**

- Windows Authenticode signing is used for release binaries.
- Update manifests are signed and verified before installation.
- A failed signature check aborts the update.
- The signing key is stored in a hardware-backed or otherwise protected store.
- An update rollback path exists.

**Evidence:** [DECISION] release security requirement.
**Depends on:** OPS-003, REL-003.

## 10. Reliability

### REL-001 — Profile durability (P0)

**Requirement:** Profile and session data survive crashes, forced exits, and upgrades.

**Acceptance criteria:**

- Session journal writes are atomic.
- A previous good snapshot is retained.
- Schema migrations are tested.
- A simulated crash during write recovers without losing the whole session.
- User data is never stored inside the installation directory.

**Evidence:** [DECISION] reliability requirement.
**Depends on:** TAB-008, RESTORE-003.

### REL-002 — Crash diagnostics (P1)

**Requirement:** Diagnose crashes locally without collecting page content or secrets.

**Acceptance criteria:**

- Crash metadata includes version, OS build, process type, and stack signature.
- URLs, form values, and page contents are excluded or scrubbed.
- The user can export a diagnostic bundle manually.
- Upload is opt-in and explained.
- Diagnostics do not degrade normal browsing performance.

**Evidence:** [DECISION] reliability/privacy requirement.
**Depends on:** PRIV-005.

### REL-003 — Update rollback (P1)

**Requirement:** A failed or incompatible update can be rolled back without destroying the profile.

**Acceptance criteria:**

- The previous working version is retained or re-downloadable.
- Profile migration is backward-compatible for at least one version.
- A rollback drill is completed before beta.
- The user is informed if a rollback is required.

**Evidence:** [DECISION] release reliability requirement.
**Depends on:** SEC-006, OPS-003.

## 11. Diagnostics and benchmarks

### BENCH-001 — Reproducible harness (P0)

**Requirement:** Performance claims come from a versioned harness, not ad-hoc observation.

**Acceptance criteria:**

- Harness scripts are stored in the repository or a linked repository.
- Workloads, site lists, browser versions, OS build, hardware, power plan, and network conditions are recorded.
- Runs are repeated and reported as median plus spread.
- Raw data is retained.
- The harness can run against Chrome/Edge as references.

**Evidence:** [DECISION] measurement integrity.
**Depends on:** none.

### BENCH-002 — Metric definitions (P0)

**Requirement:** Define every metric before measuring it.

**Definitions:**

- **Cold start:** process creation to address bar accepting input, with no prior browser process.
- **Warm start:** full exit then relaunch with the same profile.
- **Tab-switch latency:** input event to first presented frame.
- **Memory:** working set, private bytes, commit, shared, and GPU recorded separately.
- **Restore time:** launch to selected tab interactive, and launch to full session loaded.
- **Input latency:** input event to visible response.
- **Crash/OOM rate:** crashes and out-of-memory events per session-hour.

**Acceptance criteria:**

- Each metric has a definition, tool, and unit.
- Reports do not combine incompatible metrics.
- Shared memory is not double-counted.
- A reader can reproduce the measurement from the method.

**Evidence:** [DOC] Chromium/Firefox memory behavior; [DECISION] measurement policy.
**Depends on:** none.

### BENCH-003 — Publish raw data (P1)

**Requirement:** Public performance claims link to raw data and methodology.

**Acceptance criteria:**

- Published reports include hardware, versions, workload, repetitions, median, and spread.
- Raw CSV/JSON and scripts are available where legally possible.
- Vendor claims are labeled as vendor claims.
- No cherry-picked single run is presented as typical.

**Evidence:** [DECISION] transparency policy.
**Depends on:** BENCH-001, BENCH-002.

### BENCH-004 — Regression gates (P1)

**Requirement:** Performance and reliability regressions block releases.

**Acceptance criteria:**

- CI or a release checklist compares key metrics against the previous release.
- A regression beyond a documented threshold requires an ADR or a fix.
- Startup, tab switch, restore, memory pressure, and crash rate are covered.
- The gate is reviewed after each phase.

**Evidence:** [DECISION] quality gate.
**Depends on:** BENCH-001, BENCH-002.

## 12. Platform and operations

### OPS-001 — Windows baseline (P0)

**Requirement:** Windows 10/11 x64 is the initial supported platform.

**Acceptance criteria:**

- The shell and engine run on supported Windows 10/11 builds.
- 4 GB, 8 GB, and 16 GB systems are part of the test matrix.
- ARM64 is explicitly out of scope for the first alpha unless validated.
- Unsupported configurations produce a clear message, not a crash.

**Evidence:** [DECISION] product scope.
**Depends on:** none.

### OPS-002 — Installer and uninstaller (P1)

**Requirement:** Installation is per-user where possible and does not require administrator rights for normal use.

**Acceptance criteria:**

- Installer and uninstaller are signed.
- Uninstall offers a clear choice to keep or remove profile data.
- No system-wide settings are changed without consent.
- No existing browser is modified.
- Installation does not require a reboot.

**Evidence:** [DECISION] product requirement.
**Depends on:** SEC-006.

### OPS-003 — Update channel (P0)

**Requirement:** Provide signed stable/beta update channels with rollback.

**Acceptance criteria:**

- Update checks are documented and can be disabled.
- Beta and stable channels are separate.
- Updates are verified before installation.
- A failed update does not leave the browser unusable.
- Release notes describe security fixes at an appropriate level.

**Evidence:** [DECISION] release requirement; [DOC] Chrome release cadence.
**Depends on:** SEC-002, SEC-006, REL-003.

### OPS-004 — Data retention on uninstall (P1)

**Requirement:** Uninstalling does not silently destroy user data.

**Acceptance criteria:**

- The user is asked whether to keep or delete profile data.
- The default is to keep data unless the user chooses deletion.
- The uninstaller reports what remains.
- A clean removal path exists for users who want it.

**Evidence:** [DECISION] product requirement.
**Depends on:** PRIV-001, OPS-002.

### OPS-005 — ARM64 (P3)

**Requirement:** Evaluate Windows on ARM after the x64 alpha is stable.

**Acceptance criteria:**

- Engine/CEF ARM64 support is verified.
- Performance and battery are measured.
- Codec/DRM support is verified.
- A go/no-go ADR is written.

**Evidence:** [HYPOTHESIS] future platform.
**Depends on:** OPS-001, COMP-005.

## 13. Release gates

| Gate | Requirements | Evidence required | Status |
|---|---|---|---|
| **Gate 0 — Foundation** | Audit complete; architecture decision recorded; security principles; requirements; roadmap; build baseline. | This document set, ADR, clean build/test (blocked until Rust is available). | **In progress.** |
| **Gate 1 — Engine feasibility** | CEF spike runs; navigation/rendering/downloads/permissions; sandbox and Site Isolation verified; extension target assessed; media/DRM tested; update plan drafted. | `ENGINE-SPIKE.md` with measurements and go/no-go. | Not started. |
| **Gate 2 — Core alpha** | Basic browsing, tabs, tab lifecycle, progressive restore, Feather Engine, clean UI, privacy defaults, crash recovery. | Test reports, benchmark baseline, security review. | Not started. |
| **Gate 3 — Public beta** | Site compatibility suite, extension target, signed updates, vulnerability process, accessibility audit, published benchmark methodology. | Release checklist, signed build, public report. | Not started. |
| **Gate 4 — 1.0** | No unresolved critical security/data-loss defects; performance/reliability targets met; support and rollback proven. | Final audit and release notes. | Not started. |

## 14. Traceability

| Pain point | Primary requirements |
|---|---|
| PAIN-001 Many tabs sluggish | PERF-001, PERF-004, TAB-001, FEATHER-001 |
| PAIN-002 Background resource use | PERF-005, FEATHER-002, FEATHER-003 |
| PAIN-003 Restore overload | PERF-002, RESTORE-001, RESTORE-004 |
| PAIN-004 Reload/state loss | TAB-004, TAB-005, TAB-009 |
| PAIN-005 UI clutter | UX-001, UX-004 |
| PAIN-006 Privacy confusion | PRIV-002, PRIV-003, UX-006 |
| PAIN-007 Blocking breakage | COMP-003, PRIV-004 |
| PAIN-008 Confusing memory figures | PERF-003, UX-005 |
| PAIN-009 Slow startup | PERF-002, RESTORE-001, RESTORE-004 |
| PAIN-010 Battery drain | PERF-006, FEATHER-007 |
| PAIN-011 Forced features | UX-001, UX-004 |
| PAIN-012 Opaque suspension | TAB-007, UX-005, FEATHER-005 |

## 15. Open product questions

1. Is extension compatibility a must-have for the first public release, a later feature, or out of scope?
2. Is DRM-protected video (Netflix, Spotify, premium video) required for alpha?
3. Which Windows versions and hardware configurations are the minimum supported target?
4. Is a native shell acceptable if it slows visual iteration, or is a web UI required for design velocity?
5. Should NOVA ship a built-in ad/tracker blocker, or rely on extensions?
6. What is the acceptable reload latency for a suspended tab on the reference machine?
7. How much resource detail should be visible by default?
8. Is a "gaming mode" a real user need or a feature looking for a problem?
9. What is the update cadence and support window for NOVA itself?
10. What evidence would justify moving from CEF to a thin Chromium fork?

These questions should be resolved by the Phase 1 spike, user research, and ADRs, not by assumption.
