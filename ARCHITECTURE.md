# NORT Architecture — ADR-0001: Engine and Shell Strategy

## Current REBIRTH implementation (2026-12-02)

The original ADR below is retained as history. The executable browser is now
`spikes/cef-shell`: Win32 C++ UI/TabManager, CEF engine adapter, Rust policy and
SQLite storage worker behind bounded FFI operations. Chrome Runtime remains
experimental; CEF sandbox, Site Isolation and network AppContainer are retained.
Session schema includes pinned tabs, groups/workspaces; site data schema v10
indexes normalized hosts. There is one production TabManager and storage worker.
Loaded pages are not discarded automatically when work state is unknown.
Internal UI commands stay native; external pages cannot call a generic privileged
bridge. UI owns no extra browser model. Experimental CORE-X/vault modules require
real consumers and security/runtime evidence before product activation.
Central routes and responsibilities are authoritative in AGENTS.md/BUILD.md;
current validation and remaining gates are in REBIRTH-STATUS.md.

**Date:** 2026-11-17
**Status:** Proposed. This authorizes a Phase 1 feasibility spike, not a final product engine commitment.
**Deciders:** NORT engineering, Mission 001 audit.
**Related:** [PRODUCT_REQUIREMENTS.md](PRODUCT_REQUIREMENTS.md), [ROADMAP.md](ROADMAP.md), [SECURITY.md](SECURITY.md), [BENCHMARKS.md](BENCHMARKS.md), [MARKET_RESEARCH.md](MARKET_RESEARCH.md).

## Current implementation checkpoint · Mission 014 (29 November 2026)

### Local Omnibox update · 30 November

Rust resolves native address/search input and supplies up to eight deduplicated
suggestions through BrowserData operation 20. Its existing storage worker searches
at most 256 recent bookmarks and 512 recent visits, using bound literal parameters;
no schema migration, remote autocomplete or UI-thread disk access is added.
SQLite lower() folds ASCII case; this is a bounded recent window, not full-library
search. A 150 ms one-shot UI timer coalesces edits, with one worker request in
flight and one latest replacement. Replies must match current text, focus and
eligibility before appearing in the native owner-drawn list. Escape/focus loss,
submission and layout changes invalidate presentation. Acceptance reuses Rust
navigation routing and final CEF policy. No operation is exposed to web JavaScript.

The initial scaffold description below is historical. The implemented browser now lives in `spikes/cef-shell`: Win32/Slate owns native controls; independent CEF browsers render tabs; the Rust static library owns SQLite persistence and deterministic navigation/resource policy. `BrowserData` copies request data into a bounded worker queue and posts completion notifications; disk work runs outside the UI thread. CEF objects, tab state and windows remain UI-thread-owned. `TabManager::Park` only follows CEF `OnBeforeClose`; unloading retains URL/title/order, not DOM, form values or back/forward history. There is no general privileged JavaScript bridge.

Audit checkpoint 2e47510: `CreateBrowserSync` still runs on the UI thread, but background restoration now admits one view at a time, blocks over foreground edits/navigation or constrained/unknown memory, and retains demand activation. Windows CI 46293811553 passed the delayed five-page serial fixture, pending restore, persistent restart and portable restart. HTTP error completion also passed. The earlier restart race is no longer reproduced in that run; Home readiness and background admission changed together, so an exact single cause is not established. Actual creation latency remains to be measured; no nonblocking or RAM-saving claim follows from bounded scheduling alone. SQLite migrations and persistent/temporary profile separation are retained. The standalone GNU SQLite 0xc0000005 probe is not established as fixed by passing MSVC integration tests.

The current adapter explicitly selects **Alloy style**. Modern CEF shares Chrome bootstrap; saying “switch runtime” is therefore insufficient. [CEF architecture](https://github.com/chromiumembedded/cef/blob/master/docs/architecture.md) describes the chrome-layer functionality; [CEF issue 3859](https://github.com/chromiumembedded/cef/issues/3859) documents limitations for extension UI in Alloy. A separate Chrome-style evaluation must demonstrate native embedding, lifecycle, profile isolation, sandbox, resource cost and benign local extensions before any migration. It does not grant Google authentication approval, Chrome Sync access or codec licensing. Keep the current engine while Foundation is repaired. Passwords, personal autofill, extensions and Sync are not active product capabilities.

The pinned engine is CEF 156.0.30 / Chromium 156.0.8078.96. Its continued security support requires checking the [official build index](https://cef-builds.spotifycdn.com/index.html) and upstream security releases at release time; this checkpoint does not certify that it is the latest patched version. No engine download or migration was performed for this audit.

## 1. Context

NORT is a Windows-first browser project for modest computers (4 GB, 8 GB, and 16 GB RAM). The product promise is not a single low idle-memory number; it is a computer that **feels faster while browsing**: fast startup, immediate interface response, fluid tab switching, intelligent memory management, progressive session restoration, strong web compatibility, a premium interface, and credible security and privacy.

The current repository is a pure Rust policy scaffold. It does not contain a browser engine, a GUI, a network stack, or a renderer. It has:
- A tab activity enum and a conservative suspension-eligibility check.
- A pure resource-pressure policy.
- Navigation-target and profile-ID validation.
- Configuration types.
- Placeholder security and diagnostics modules.

The architecture must satisfy these constraints:

1. **Web compatibility is non-negotiable.** NORT must not fake web-platform features or alter engine behavior to win a benchmark.
2. **Sandboxing and Site Isolation are non-negotiable.** They must not be disabled for performance.
3. **The engine is the largest cost and risk.** Rendering, JavaScript, networking, GPU composition, media, permissions, and security updates are a multi-year engineering surface.
4. **Chromium moves quickly.** Chrome moved to a two-week stable release cycle starting with Chrome 153 in September 2026; Extended Stable remains on an eight-week cadence [S1]. Any downstream browser or embedder must track security fixes against that cadence.
5. **A full Chromium fork is far beyond the current team and hardware.** Published estimates for maintaining and advancing Chromium are around $1 billion annually; hard-forking is estimated at hundreds of millions to low billions annually [S2]. Those are estimates, not invoices, but they establish the order of magnitude.
6. **The current audit machine cannot build Chromium.** It has 8 GB RAM, about 25 GB free disk, and no Rust, CMake, MSVC, Visual Studio Build Tools, or depot_tools. Chromium's Windows build documentation requires at least 8 GB RAM (16+ GB recommended), 100 GB free disk, Visual Studio 2026, and the Windows SDK [S3].
7. **NORT needs evidence before commitment.** The right next step is a timeboxed spike that measures what an embedder can actually do, not an irreversible engine choice made from intuition.

## 2. Decision

NORT adopts a **staged engine strategy**:

1. **Use CEF for a timeboxed Phase 1 feasibility spike.** Start with a CEF binary distribution and a minimal windowed browser. Do not build Chromium from source for the first spike unless the binary path is blocked.
2. **Keep Rust as the coordination and policy layer.** Rust owns tab metadata and lifecycle policy, session journaling, progressive-restore scheduling, resource-pressure policy, settings, and diagnostics. It does not own rendering, JavaScript, networking, GPU composition, sandboxing, or Site Isolation.
3. **Use a native Windows shell for browser chrome.** The tab strip, address bar, menus, and settings should not depend on a second web runtime. Validate the native shell's composition with CEF early, including input, IME, accessibility, and window resizing.
4. **Do not authorize a full Chromium fork now.** A full fork is a later, funded product decision. A thin Chromium patch set is also not authorized until the CEF spike identifies a concrete limit that cannot be solved another way.
5. **Gate the product engine decision on measured evidence.** After the spike, write ADR-0002 with a go/no-go decision for CEF as the product engine, or a justified move to a thin fork or another approach.
6. **Preserve sandboxing and Site Isolation in every option.** A benchmark result obtained by disabling either is invalid and will not be shipped.

In one sentence: **CEF is the experiment, not automatically the product; Rust is the policy brain, not the renderer; the native shell is the responsiveness layer; and the fork decision waits for evidence.**

## 3. Alternatives considered

### 3.1 CEF (Chromium Embedded Framework)

**What it is:** A framework for embedding Chromium in another application. CEF provides a C++ API, prebuilt binary distributions, and a multi-process architecture built on Chromium [S4][S5].

**Advantages**

- Fastest credible path to a real rendering engine and a browsing prototype.
- Inherits Chromium's web-platform behavior, multi-process model, and (when correctly configured) sandboxing.
- Prebuilt binary distributions avoid a full Chromium build for the first experiment.
- Large body of embedder documentation and sample applications.
- Allows NORT to focus its own engineering on lifecycle policy, restore, UI, and diagnostics.

**Disadvantages and unknowns**

- CEF is not a browser product. It provides embedding primitives, not a complete Chrome-equivalent shell.
- Extension support is limited. CEF's Alloy-style runtime blocks `chrome://extensions`; extension functionality that requires Chrome UI is not supported in Alloy style. A windowed Chrome-style CEF browser can load `chrome://extensions`, but that is not the same as full Chrome Web Store parity [S6].
- CEF releases track Chromium milestones but may not ship on the same day as a Chromium security release. The lag and emergency-patch path must be measured.
- Codec and DRM support depend on the build configuration and licensing; a CEF build is not automatically Chrome-equivalent.
- The C++ API and process model add a language boundary. Rust bindings exist in the ecosystem but must be evaluated; a C++ host with a Rust static library may be more reliable.
- CEF does not inherently use less memory than Chrome. It inherits Chromium's process model. NORT's savings must come from lifecycle policy, restore scheduling, and shell efficiency, not from the word "CEF."
- Binary size and update packaging are significant.

**Verdict:** **Use for the Phase 1 spike.** It is the cheapest way to generate real evidence about navigation, rendering, sandboxing, Site Isolation, extensions, media, and update operations. Do not treat it as the final product until the gates in section 8 pass.

### 3.2 Chromium Content API / custom embedder

**What it is:** An embedder built directly on Chromium's `//content/public` API and other Chromium layers. The embedder implements the browser UI, profiles, downloads, permissions, and related browser behavior, and tracks Chromium source [S7].

**Advantages**

- More control than CEF over the browser process, UI, and feature integration.
- Can use Chromium's browser-layer components if the project is willing to maintain them.
- Potentially closer to Chrome behavior, including extension support, if the Chrome layers are brought up.

**Disadvantages**

- `//content/public` is an embedder API inside the Chromium tree, not a separately versioned third-party SDK. Embedders track Chromium source and absorb upstream changes.
- Requires a Chromium checkout, build infrastructure, and deep Chromium expertise.
- Implementing a browser shell, profiles, downloads, permissions, extensions, and updates is a large project before the first user-visible feature.
- Extension support is not free; it requires the relevant Chrome layers and ongoing compatibility work.
- Security updates become NORT's responsibility at the source level.

**Verdict:** **Not now.** It is in the same cost class as a thin fork, with less leverage than starting from CEF. Revisit only if the CEF spike proves a hard limit and the project has a funded Chromium build/update capability.

### 3.3 Full Chromium fork

**What it is:** NORT owns a divergent Chromium codebase and ships a browser built from it.

**Advantages**

- Maximum control over process model, memory policy, UI integration, and browser features.
- The most credible path to deep Chrome extension parity if the Chrome layers are retained.
- Ability to patch engine behavior that CEF does not expose.

**Disadvantages**

- Enormous build and release engineering: Chromium builds require substantial RAM, disk, and tooling [S3].
- Permanent security-response burden against a two-week upstream cadence [S1].
- Merge conflicts, patch maintenance, and regression testing across a massive codebase.
- Cost estimates for hard-forking are in the hundreds of millions to low billions annually [S2].
- Legal, trademark, code-signing, update-infrastructure, and support obligations.
- A small team cannot credibly maintain this while also building a product.

**Verdict:** **Not authorized.** This is not a realistic Mission 002 step. It should be reconsidered only with a funded team, a concrete requirement that CEF and a thin fork cannot meet, and a multi-year maintenance plan.

### 3.4 Thin Chromium fork / patch set

**What it is:** Track upstream Chromium, apply a small set of patches, and build a browser or embedder from source. This is less divergent than a hard fork but still requires Chromium builds and security rebases.

**Advantages**

- More control than CEF over specific engine behavior.
- Can preserve Chrome layers for extension compatibility if the project chooses that route.
- Smaller patch surface than a hard fork.

**Disadvantages**

- Still requires Chromium build infrastructure, CI, and security tracking.
- Every upstream release can invalidate patches.
- The two-week cadence makes a small team's patch queue a permanent liability.
- "Thin" is a scope claim, not a cost guarantee.

**Verdict:** **Later option, gated.** Consider it only if the CEF spike demonstrates a hard product limit (for example, extension parity is P0 and CEF cannot deliver it) and the project can fund the build/update capability.

### 3.5 WebView2, Electron, or Tauri

These are useful application platforms, but they are not a browser foundation:

- **WebView2** embeds Microsoft Edge's engine. It is Windows-only, has limited process-model control, does not provide a full browser shell or Chrome extension parity, and couples NORT to Microsoft's runtime and update cadence.
- **Electron** bundles Chromium and Node.js for application development. It is heavy for a browser shell and does not provide the browser features NORT needs.
- **Tauri** uses the OS webview (WebView2 on Windows) for the UI. It is a good fit for many apps, but it adds a second web runtime to a product whose promise is responsiveness, and it does not solve the engine/browser problem.

**Verdict:** **Rejected for the core browser.** A WebView2-based surface may be considered later for a non-core settings/help page only if measurements justify it. It should not host the tab strip or address bar in the alpha.

### 3.6 Rust-only engine or Servo

Rewriting Blink/V8/Skia in Rust is not a realistic path to general web compatibility for this project. Servo is an important research project, but it is not a drop-in general-purpose browser engine for NORT's compatibility target. Rust is valuable in the coordination layer; it is not a shortcut to an engine.

**Verdict:** **Rejected.**

## 4. Comparison summary

Ratings are qualitative and relative to NORT's constraints. They are not benchmark scores.

| Criterion | CEF | Content API / custom embedder | Full fork | Thin fork |
|---|---|---|---|---|
| Time to first browsing prototype | **Best** | Slow | Very slow | Slow |
| Control over browser UI | Good | High | Highest | High |
| Control over engine internals | Low–medium | Medium–high | Highest | Medium–high |
| Chrome extension parity | Low | Medium (if Chrome layers) | High (if retained) | Medium–high |
| Web compatibility | High (Chromium) | High (Chromium) | High (Chromium) | High (Chromium) |
| Memory overhead | Inherits Chromium | Inherits Chromium | Inherits Chromium | Inherits Chromium |
| Startup | Depends on shell and engine init | Depends on implementation | Depends on implementation | Depends on implementation |
| Security-update burden | Medium (CEF/Chromium tracking) | High | Very high | High |
| Build infrastructure | Low for binary CEF; high for source CEF | High | Very high | High |
| Rust integration | C++ boundary; C ABI possible | C++ boundary | C++ boundary | C++ boundary |
| Long-term cost | Medium | High | Extreme | High |
| Fit for an independent team now | **Best for a spike** | Poor | Unacceptable | Poor until funded |

**Important:** CEF does not have a memory advantage by definition. All Chromium-based options inherit Chromium's process model and baseline. NORT's differentiation must come from policy, restore scheduling, shell efficiency, and measurement discipline.

## 5. Proposed architecture

### 5.1 Process and component model

```text
┌──────────────────────────────────────────────────────────────┐
│ NORT browser process                                         │
│                                                              │
│  ┌────────────────────────┐   ┌───────────────────────────┐  │
│  │ Native shell           │   │ Rust coordination core    │  │
│  │ WinUI 3 or Win32       │◄─►│ tab state machine         │  │
│  │ tab strip, address bar │   │ session journal           │  │
│  │ menus, settings, a11y  │   │ pressure policy           │  │
│  └───────────┬────────────┘   │ restore scheduler         │  │
│              │                │ diagnostics               │  │
│              │                └─────────────┬─────────────┘  │
│              │                              │                │
│              ▼                              ▼                │
│  ┌────────────────────────────────────────────────────────┐  │
│  │ CEF browser host (C++)                                 │  │
│  │ navigation, profiles, permissions, downloads, UI events│  │
│  └───────────┬────────────────────────────────────────────┘  │
└──────────────┼───────────────────────────────────────────────┘
               │ Chromium multi-process boundary
     ┌─────────┼──────────────┬─────────────────┐
     ▼         ▼              ▼                 ▼
┌─────────┐ ┌─────────┐ ┌─────────────┐ ┌──────────────┐
│Renderer │ │Renderer │ │ GPU process │ │ Network/     │
│(sandbox)│ │(sandbox)│ │             │ │ utility      │
└─────────┘ └─────────┘ └─────────────┘ └──────────────┘
```

The native shell, Rust core, and CEF browser host live in the same top-level browser process for the first product architecture. Renderers, GPU, and network/utility processes are Chromium child processes with their normal privilege separation. A separate Rust process is not recommended initially because it adds IPC, lifecycle, and latency complexity without a proven benefit.

### 5.2 Responsibilities

**Native shell**

- Window and tab-strip rendering.
- Address bar, navigation controls, menus, downloads UI, settings, permission prompts.
- Keyboard, screen-reader, high-contrast, scaling, and IME behavior.
- Immediate visual feedback independent of web-content responsiveness.
- No web-platform rendering of its own in the alpha.

**Rust coordination core**

- Tab identity, ordering, lifecycle state machine, and protection flags.
- Session journal, schema migration, crash-safe persistence.
- Progressive-restore scheduler and budgets.
- Resource-pressure model, hysteresis, and policy decisions.
- Settings and user overrides.
- Diagnostics and benchmark orchestration.
- No rendering, JavaScript, networking, GPU, sandbox, or Site Isolation implementation.

**CEF browser host**

- Engine initialization and shutdown.
- Browser instances, navigation, renderer lifecycle, permissions, downloads, and profile integration.
- Chromium child-process management.
- Sandbox and Site Isolation configuration.
- Engine events translated into a narrow command/event API for the Rust core.
- No product policy decisions beyond what is required to keep the engine safe and functional.

### 5.3 Rust/C++ boundary

Recommended for the spike: **Rust static library with a narrow C ABI, linked into the C++ host.**

Rules:

- No Rust panics across the FFI boundary. Catch and convert to error codes at the boundary.
- Opaque handles, versioned ABI, explicit ownership, and UTF-8 strings with length.
- Commands and events, not per-frame callbacks. Do not cross the boundary for every mouse move or paint.
- UI-thread affinity is explicit. Policy evaluation runs on a dedicated thread; UI mutations are marshalled to the UI thread.
- Bounded queues and backpressure. A busy engine must not cause unbounded memory growth in the policy layer.
- No blocking calls on the UI thread.
- Contract tests against a fake engine and integration tests against CEF.

Alternatives:

- **Rust host using CEF C API/bindings:** evaluate, but do not assume maturity or coverage. A C++ host is the lower-risk spike.
- **Separate Rust process with IPC:** consider later if isolation or crash containment justifies the complexity. Not the default.

### 5.4 Native versus web-based UI

| Criterion | Native shell | Web-based shell |
|---|---|---|
| Startup | Potentially faster; no second web runtime | Extra runtime and page initialization |
| Memory | Lower baseline if implemented leanly | Additional engine/process overhead |
| Input latency | Direct OS event handling | Web event loop and compositor in the path |
| Accessibility | Strong OS integration if built correctly | Depends on web accessibility and the host |
| IME | Native text input APIs | Requires careful host integration |
| Visual iteration | Slower | Faster |
| Cross-platform reuse | Lower | Higher |
| Risk | More UI engineering | A second engine can undermine the performance promise |

**Recommendation:** native shell. Evaluate **WinUI 3 / Windows App SDK** first for visual quality and accessibility, with **Win32 + Direct2D/DirectWrite** as the fallback if CEF child-window composition, airspace, or IME behavior is unacceptable. Do not use WebView2/React for the tab strip or address bar in the alpha.

This is a provisional choice. The Phase 1 spike must test:

- CEF windowed browser content inside the native shell's content region.
- Resize, snap, multi-monitor, DPI changes, and window-state transitions.
- Address-bar IME composition (Chinese, Japanese, Korean).
- Screen-reader navigation and focus order.
- Airspace/clipping issues between XAML and the CEF child window.
- Startup and memory overhead of the shell alone.

If WinUI 3 cannot host CEF cleanly, switch to Win32/Direct2D rather than adding a web UI. If neither native path meets the bar, evaluate CEF off-screen rendering (OSR) with full awareness of its input, accessibility, and performance costs.

### 5.5 Data ownership

| Data | Owner | Notes |
|---|---|---|
| Tab identity, order, lifecycle state, protection flags | Rust core | Serializable, testable, no page content. |
| Session journal and restore budget | Rust core | Atomic writes, versioned schema, no secrets. |
| Resource-pressure state and policy decisions | Rust core | Derived from OS/engine signals. |
| Settings and user overrides | Rust core | Versioned; no plaintext secrets. |
| Cookies, cache, local storage, site permissions, credentials | Chromium/CEF profile | Use engine/OS facilities; do not duplicate secrets. |
| Page state, DOM, JavaScript, GPU resources | Chromium/CEF | Rust never owns or inspects page contents. |
| Crash metadata | Rust core + engine | Scrubbed; opt-in upload. |

The boundary must be explicit: the Rust core decides **what should happen to a tab**; the CEF host decides **how to ask Chromium to do it safely**.

## 6. Security architecture

### 6.1 Non-negotiable controls

- **Sandbox:** renderers, GPU, and utility processes run with Chromium's sandbox. No `--no-sandbox`, no unsandboxed renderer fallback, no "performance mode" that disables it.
- **Site Isolation:** enabled and verified. A process-model test must show cross-site documents in separate processes where Chromium's policy requires it.
- **No remote debugging in release.** Debug ports and automation endpoints are disabled in shipped builds.
- **Permission prompts:** camera, microphone, screen sharing, notifications, geolocation, USB/Bluetooth, and downloads use explicit prompts. Defaults are deny/ask, not silent allow.
- **Untrusted inputs:** web content, downloads, extensions, IPC messages, and command-line arguments are untrusted. Validate at the boundary.
- **No custom cryptography.** Use OS/engine credential storage and reviewed libraries. Never store passwords or tokens in plaintext.
- **Profile separation:** profile data lives outside the source tree and version control. Use OS user-bound protection where available.
- **Telemetry:** no undisclosed telemetry. Crash reports are opt-in and scrubbed. Enumerate engine/vendor network calls.
- **Updates:** signed binaries and update manifests. A failed signature check aborts the update. Keep a rollback path.

### 6.2 CEF-specific security work for the spike

- Verify the Windows sandbox helper/subprocess configuration and confirm no unsandboxed renderer is created.
- Verify Site Isolation with a controlled cross-site test, not just a flag check.
- Inspect the default command line for debugging, automation, or unsafe switches.
- Verify permission handling and download behavior.
- Test CEF's behavior when a renderer crashes or hangs.
- Confirm that the CEF version's security advisories are tracked and that a rebuild path exists.
- Verify that the chosen CEF build has a clear codec/DRM licensing position.

### 6.3 Update and vulnerability response

The project must define, before public alpha:

- The pinned CEF/Chromium version and build configuration.
- A monitoring process for Chromium and CEF security advisories.
- A triage severity matrix and response targets.
- A rebuild/test/release runbook for critical vulnerabilities.
- A signed-update and rollback procedure.
- A private vulnerability-reporting channel.

The two-week Chrome cadence [S1] means "we will update when convenient" is not a plan. If NORT cannot staff the update path, it should not ship a Chromium-based browser to the public.

## 7. Build, CI, and release

### 7.1 Current environment (audit result)

- 8 GB RAM.
- About 25.3 GB free disk.
- Windows 11 Home.
- No Rust toolchain.
- No CMake, MSVC, Visual Studio Build Tools, or depot_tools.
- Chromium source builds are not possible on this machine.

### 7.2 Minimum environment for the spike

- Rust stable toolchain (with permission).
- Visual Studio 2026 with "Desktop development with C++" and the Windows 11 SDK, or the current CEF-supported equivalent.
- CMake and Ninja.
- A dedicated Windows build workstation or CI runner with at least 16 GB RAM and 200 GB free SSD space for source builds.
- Network access for CEF/Chromium dependencies, subject to the project's supply-chain policy.

The first CEF spike may use a binary distribution, which avoids a Chromium source build. That still requires the C++ toolchain and CMake. A source build should be treated as a separate, funded capability, not a prerequisite for the first experiment.

### 7.3 CI and release

- Windows CI runner with cached dependencies.
- Pinned toolchain and CEF/Chromium versions.
- Unit tests for the Rust policy core.
- Contract/integration tests for the CEF adapter.
- Signed release artifacts.
- SBOM and provenance records.
- Update manifests signed and verified.
- A rollback drill before beta.

## 8. Decision gates

The spike must produce a written `ENGINE-SPIKE.md` with raw measurements and a go/no-go recommendation. The gates are:

| Gate | Question | Evidence | If it fails |
|---|---|---|---|
| **G1 — Environment** | Can the team build and run a CEF sample on a supported Windows environment? | Build log, version manifest, sample app. | Fix the environment or choose a different spike; do not proceed on assumptions. |
| **G2 — Core browsing** | Do navigation, rendering, tabs, downloads, PDF, permissions, and profile basics work? | Demo + test checklist. | Identify whether the gap is CEF, the shell, or configuration. |
| **G3 — Security** | Are sandbox and Site Isolation actually active? Are unsafe switches absent? | Process-model test, security review. | Stop. Do not ship or continue with a security regression. |
| **G4 — Compatibility** | Do the site suite, media/codecs, DRM, and the chosen extension target work? | Compatibility matrix, extension test, media test. | Re-scope the product or evaluate a thin fork with funding. |
| **G5 — Performance** | What are startup, tab-switch, memory, restore, and input-latency baselines versus Chrome/Edge on the same machine? | `BENCHMARKS.md` protocol, raw data. | Optimize the shell/policy or reconsider the engine; do not invent a win. |
| **G6 — Update viability** | Can NORT track CEF/Chromium security releases and ship a patched build? | Update runbook, dry-run, source-build estimate. | Do not ship publicly; a browser without a security-update path is not viable. |
| **G7 — Product decision** | Does CEF meet the target with acceptable cost? | ADR-0002. | Move to a thin fork only with a funded plan, or re-scope. |

## 9. Consequences

### Positive

- The project gets a real rendering engine and a measurable prototype without committing to a multi-year fork.
- Rust remains focused on the parts where it adds safety and testability: policy, state, session durability, and diagnostics.
- A native shell supports the "instant experience" promise better than a second web runtime.
- Security and compatibility remain engine-owned, with explicit verification gates.
- The decision is reversible until the product engine gate.

### Negative

- CEF may not satisfy extension parity, media/DRM requirements, or update responsiveness.
- The project becomes a two-language system (C++ host + Rust core), with FFI and build complexity.
- The native shell requires significant UI, accessibility, and IME work.
- CEF inherits Chromium's memory baseline; NORT may not be dramatically lighter than Chrome.
- A public Chromium-based browser still carries a permanent security-update burden.

### Risks and mitigations

| Risk | Likelihood | Impact | Mitigation |
|---|---|---|---|
| CEF extension gap invalidates the product promise | Medium–high | High | Decide the extension target before building; test early; if Full parity is P0, plan a funded thin fork or re-scope. |
| CEF security releases lag Chromium | Medium | High | Monitor advisories; maintain a source-build/emergency-patch path; set an update SLA. |
| Media/DRM support is missing or unlicensed | Medium | High | Test codecs/Widevine in the spike; document licensing; do not claim support prematurely. |
| Native + CEF composition fails (airspace, IME, accessibility) | Medium | Medium–high | Prototype WinUI 3 and Win32 fallback early; consider OSR only with measured trade-offs. |
| Rust/C++ FFI bugs or crashes | Medium | Medium | Narrow C ABI, no panics across FFI, contract tests, fuzzing at boundaries. |
| Memory savings are smaller than expected | High | Medium | Measure; focus on responsiveness, restore, and transparency rather than a single memory number. |
| Build infrastructure is insufficient | High | Medium | Provision a dedicated workstation/CI with permission; do not attempt a Chromium build on the audit machine. |
| Two-week upstream cadence outpaces the team | High | High | Do not ship publicly without a staffing/update plan; consider a supported CEF distribution and automation. |
| Another Chromium clone with no differentiation | Medium | High | Validate the combined native-shell + policy + restore + clean-UI experience with users; measure outcomes. |

## 10. What would justify revisiting the engine decision

A move beyond CEF requires **all** of the following:

1. A concrete, user-visible requirement that CEF cannot meet.
2. Evidence that the requirement matters to the target user, not just to the team.
3. A funded build/CI/security-update capability.
4. A realistic patch-maintenance plan against the two-week Chromium cadence.
5. A security review that accepts the added responsibility.
6. An ADR that records the trade-offs and the migration cost.

Without those, "more control" is not a sufficient reason to fork.

## 11. Open questions for the spike

1. What is the extension compatibility target: none, curated, developer-only, or full Chrome Web Store?
2. Is DRM-protected video required for alpha, and can the chosen CEF build support it legally and technically?
3. Which native UI framework passes the composition/IME/accessibility test: WinUI 3, Win32/Direct2D, or another approach?
4. Is a Rust static library with C ABI sufficient, or is a separate process needed for crash containment?
5. What is the measured CEF release lag after a Chromium security release?
6. Can the project build CEF from source on its CI within a reasonable time and cost?
7. How much of Chrome's profile/session behavior can NORT reuse without inheriting unwanted services or telemetry?
8. What is the minimum viable shell for the spike: one window, tabs, address bar, downloads, permissions, and a session journal?
9. What performance baseline is required to justify continuing after the spike?
10. What is the fallback if CEF cannot meet the extension or DRM requirement without a fork?

## 12. Sources

Source IDs [S1]–[S7] are local to this document.

| ID | Source | Publisher | Date | URL | Used for |
|---|---|---|---|---|---|
| S1 | “Chrome is moving to a two-week release cycle” | Chrome for Developers | 2026-03-03 | https://developer.chrome.com/blog/chrome-two-week-release | Two-week stable cadence; Chrome 153 in September 2026; Extended Stable remains eight weeks. |
| S2 | “Break Google's Search Monopoly without Breaking the Web” | Open Web Advocacy | Accessed 2026-11-17 | https://open-web-advocacy.org/blog/break-googles-search-monopoly-without-breaking-the-web/ | ~$1B annual Chromium maintenance estimate; hard-fork estimate of hundreds of millions to low billions annually. |
| S3 | “Checking out and Building Chromium for Windows” | Chromium Project | Accessed 2026-11-17 | https://chromium.googlesource.com/chromium/src/+/main/docs/windows_build_instructions.md | 8 GB minimum RAM, 16+ GB recommended, 100 GB free disk, Visual Studio 2026, Windows SDK. |
| S4 | Chromium Embedded Framework repository | CEF Project | Accessed 2026-11-17 | https://github.com/chromiumembedded/cef | CEF as a Chromium embedder; binary distributions and build model. |
| S5 | CEF General Usage documentation | CEF Project | Accessed 2026-11-17 | https://chromiumembedded.github.io/cef/general_usage | CEF architecture, processes, and application structure. |
| S6 | “Support of chrome://extensions for Alloy-Style” (issue #3859) | CEF Project | 2024-12-18 | https://github.com/chromiumembedded/cef/issues/3859 | Alloy-style blocks `chrome://extensions`; extension UI requires a Chrome-style window. |
| S7 | Content API README | Chromium Project | Accessed 2026-11-17 | https://chromium.googlesource.com/chromium/src/+/HEAD/content/public/README.md | `//content/public` is the embedder API inside the Chromium tree; not a separately versioned third-party SDK. |
| S8 | “Process Model and Site Isolation” | Chromium Project | Accessed 2026-11-17 | https://chromium.googlesource.com/chromium/src/+/main/docs/process_model_and_site_isolation.md | Chromium multi-process model and Site Isolation. |
| S9 | “Quality of Service” | Microsoft Learn | Updated 2025-07-14 | https://learn.microsoft.com/en-us/windows/win32/procthread/quality-of-service | Windows QoS/EcoQoS facilities. |
