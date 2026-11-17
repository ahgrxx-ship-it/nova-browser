# User Pain Points — Evidence Register

**Status:** Mission 001 working register. This is not a prevalence study.
**Date:** 2026-11-17
**Source IDs** such as `[S2]` refer to the source register in [MARKET_RESEARCH.md](MARKET_RESEARCH.md#11-source-register).

## 1. How to read this document

Each entry is classified as one of:

- **Technical:** a reproducible behavior or trade-off in browser/engine architecture.
- **Preference:** a user-facing expectation or taste that requires user research.
- **Mixed:** a real technical mechanism whose severity depends on user behavior and expectations.

Confidence refers to the strength of the evidence reviewed, **not** to how many users are affected. No review counts, percentages, or population estimates are asserted.

## 2. Summary register

| ID | Pain point | Type | Confidence | Linked requirements |
|---|---|---|---|---|
| PAIN-001 | Many open tabs make the browser feel sluggish and memory-heavy. | Mixed | High for mechanism; medium for prevalence | PERF-001, PERF-004, TAB-001, FEATHER-001 |
| PAIN-002 | Background tabs consume memory and CPU when the user is not looking at them. | Technical | High for mechanism | PERF-005, FEATHER-002, FEATHER-003 |
| PAIN-003 | Restoring a large session makes startup slow and can trigger another memory spike. | Technical | Medium | PERF-002, RESTORE-001, RESTORE-004 |
| PAIN-004 | Discarding or sleeping tabs causes reload delays and can lose in-page context. | Technical | High for trade-off; medium for frequency | TAB-004, TAB-005, TAB-009 |
| PAIN-005 | Browser chrome feels cluttered, promotional, or overloaded with recommendations. | Preference | Medium | UX-001, UX-004 |
| PAIN-006 | Privacy controls are hard to find or understand. | Preference | Low–medium | PRIV-002, PRIV-003, UX-006 |
| PAIN-007 | Aggressive ad/tracker blocking breaks logins, players, or payment flows. | Technical | Medium | COMP-003, PRIV-004 |
| PAIN-008 | Browser memory figures are confusing or easy to misread. | Technical | High for metric ambiguity; medium for user confusion | PERF-003, UX-005 |
| PAIN-009 | Cold startup feels slow because of extensions, background services, or session restore. | Mixed | Medium | PERF-002, RESTORE-001, RESTORE-004 |
| PAIN-010 | Laptop battery drains faster while browsing. | Mixed | Medium | PERF-006, FEATHER-007 |
| PAIN-011 | Forced features, AI surfaces, or recommendation prompts interrupt browsing. | Preference | Low–medium | UX-001, UX-004 |
| PAIN-012 | Users cannot tell which tab is consuming resources or why a tab was suspended. | Mixed | Medium | TAB-007, UX-005, FEATHER-005 |

## 3. Detailed entries

### PAIN-001 — Many tabs feel sluggish and memory-heavy

**Type:** Mixed.
**Mechanism:** Chromium uses multiple processes for web content, GPU, network/utility work, and the browser itself [S12]. Each loaded tab can add renderer memory and background work. The effect is real; its severity depends on the sites, extensions, process count, and available memory.
**Evidence:** Chromium's multi-process model and Site Isolation [S12]; Chrome Memory Saver and Edge Sleeping Tabs exist specifically to reduce this load [S2][S4]; Firefox unloads tabs under critical memory pressure [S10].
**What is not established:** how many users experience unacceptable sluggishness, at what tab count, on which hardware, and how much of the problem is NORT's addressable scope.
**Validation:** instrumented workload on 8 GB and 16 GB Windows machines; 5, 10, 20, and 50 tabs; measure active-tab input latency, tab-switch time, memory pressure, and reload frequency.
**Product implication:** NORT should not promise "less memory" in general. It should promise a specific, measured behavior under specific pressure, with protected work.

### PAIN-002 — Background tabs consume resources

**Type:** Technical.
**Mechanism:** Background pages can run timers, JavaScript, network polling, media, and rendering work. Even when visually idle, they can retain renderer memory.
**Evidence:** Chrome deactivates inactive tabs and protects active audio/video, screen sharing, notifications, downloads, forms, pinned tabs, and connected devices [S2]. Edge documents Sleeping Tabs [S4]. Firefox unloads inactive tabs under critical memory pressure [S10]. Brave and Opera GX document resource features [S6][S8].
**What is not established:** the distribution of background work across real user sessions and how often suspension would be noticeable.
**Validation:** per-process and system-level measurement during a controlled background-idle workload; compare freeze, discard, and no-op policies.
**Product implication:** suspension must be conservative and explainable. Killing renderers is not acceptable.

### PAIN-003 — Session restore overloads startup

**Type:** Technical.
**Mechanism:** Restoring many pages recreates renderers, network requests, and JavaScript work. If all tabs restore at once, startup can compete with the tab the user actually wants.
**Evidence:** Browser session restore is a standard feature; Chrome and Firefox document tab restoration behavior [S2][S10]. No controlled NORT measurement exists.
**What is not established:** how much of perceived startup delay is engine initialization versus session restore versus extensions.
**Validation:** restore 10, 25, and 50 tabs; measure time to first interactive tab, time to all visible tabs, peak memory, and input latency during restore.
**Product implication:** restore the selected tab first, then visible/recent tabs, and keep the rest as placeholders. Never delete a session because one tab fails.

### PAIN-004 — Discarding tabs causes reload delays and state loss

**Type:** Technical.
**Mechanism:** A discarded tab must re-fetch and re-render when selected. Scroll position and form data may or may not be restored depending on the engine and page.
**Evidence:** Chrome deactivates inactive tabs and reloads them when accessed [S2]. Firefox documents scroll-position and form-data restoration after unloading [S10]. Public discussions repeatedly raise reload annoyance, but this review did not quantify it.
**What is not established:** which page types most often lose state, and how much reload latency users tolerate.
**Validation:** suspend/restore tests on forms, long articles, video players, web mail, dashboards, and checkout flows; measure state preservation and time to interactive.
**Product implication:** prefer freeze before discard; protect forms, media, calls, downloads, and pinned tabs; make suspension visible and reversible; never present discard as free.

### PAIN-005 — UI clutter and promotions

**Type:** Preference.
**Mechanism:** Browsers surface recommendations, feature prompts, default content, and promotional tabs. Some vendors expose enterprise policies to suppress them.
**Evidence:** Microsoft Edge documents `PromotionalTabsEnabled` and `ShowRecommendationsEnabled` [S19][S20]. This proves the surfaces exist and can be controlled; it does not prove their prevalence or user impact.
**What is not established:** how much clutter users tolerate, which surfaces are useful versus annoying, and whether a clean interface is a purchase driver.
**Validation:** task-based usability test with a clean prototype versus a feature-rich mock; measure task completion, perceived clutter, and preference. Do not rely on review-site sentiment alone.
**Product implication:** default to a clean browsing surface. Optional features should be opt-in and easy to remove.

### PAIN-006 — Privacy controls are hard to understand

**Type:** Preference.
**Mechanism:** Privacy settings are spread across permissions, cookies, history, sync, telemetry, site data, and extension permissions. Users may not know what leaves the device.
**Evidence:** Browser privacy documentation is extensive, but this review did not run a usability study.
**What is not established:** which controls confuse users most and whether a simpler model improves trust.
**Validation:** task-based usability test: "block a site's microphone," "clear one site's data," "find out whether the browser sends usage data," "disable crash reports."
**Product implication:** provide a plain-language data inventory and a clear "what leaves this device" view. No undisclosed telemetry.

### PAIN-007 — Aggressive blocking breaks websites

**Type:** Technical.
**Mechanism:** Ad/tracker blockers can block scripts, frames, or endpoints that a site needs for login, playback, checkout, or comments.
**Evidence:** Brave Shields block ads and trackers by default and provide per-site controls [S7]. The compatibility trade-off is real; the frequency is site-dependent.
**What is not established:** the breakage rate across a representative site corpus.
**Validation:** run a defined compatibility suite with protection off, standard, and aggressive; record broken login, playback, checkout, and form flows.
**Product implication:** protections must be per-site adjustable and easy to disable. Never silently break a site to improve a benchmark.

### PAIN-008 — Resource figures are confusing

**Type:** Technical.
**Mechanism:** "Memory" can mean working set, private bytes, commit, shared memory, or GPU memory. Summing per-process working sets can double-count shared pages. A single total can look precise while being misleading.
**Evidence:** Chromium's process model [S12]; Chrome exposes per-tab memory usage [S2]; Firefox's engineers discuss commit space and physical memory separately [S10].
**What is not established:** which presentation users understand best.
**Validation:** compare NORT's displayed numbers with OS/ETW measurements; run comprehension tests with users.
**Product implication:** define every metric, separate CPU/GPU/shared memory, and explain what "NORT memory" includes. Prefer a simple summary with drill-down over a fake-precise total.

### PAIN-009 — Cold startup feels slow

**Type:** Mixed.
**Mechanism:** Engine initialization, GPU process startup, profile loading, extension startup, and session restore all contribute. The relative contribution varies by browser and configuration.
**Evidence:** Browser vendors invest in startup and restore; Chrome and Firefox document session/tab behavior [S2][S10]. No NORT measurement exists.
**What is not established:** the actual startup budget for a CEF-based shell on 4 GB, 8 GB, and 16 GB machines.
**Validation:** cold and warm startup on a fixed machine; measure process start to address-bar readiness, first content paint, and session restore completion; record extensions and background load.
**Product implication:** make the shell usable before the engine finishes restoring content. Do not block the address bar on background tabs.

### PAIN-010 — Laptop battery drains while browsing

**Type:** Mixed.
**Mechanism:** Rendering, JavaScript, video decode, background timers, and GPU work consume power. OS power policy and display brightness also matter.
**Evidence:** Chrome Energy Saver, Edge efficiency features, Brave Energy Saver, and Safari's battery positioning all address this [S2][S4][S6][S9]. Vendor savings claims are not independent.
**What is not established:** NORT's energy profile on Windows laptops and whether tab policies produce a measurable battery improvement.
**Validation:** power-meter or ETW-based energy measurement on a fixed laptop; identical workload, brightness, network, and power plan; compare policies.
**Product implication:** treat energy as a measured outcome, not a marketing slogan. Avoid aggressive background throttling that breaks audio, calls, or downloads.

### PAIN-011 — Forced features and recommendation prompts

**Type:** Preference.
**Mechanism:** Vendors use default surfaces, prompts, and recommendations to drive feature adoption. Some users experience this as interruption.
**Evidence:** Edge policies for promotional/recommendation content [S19][S20]. This is vendor-side evidence, not a representative user survey.
**What is not established:** which prompts are useful, which are resented, and whether users would trade features for a cleaner surface.
**Validation:** interviews and a prototype test with prompts off by default; measure feature discovery and perceived control.
**Product implication:** no promotional tabs, no forced AI surface, no recommendation carousel in the browsing chrome. Optional features are opt-in.

### PAIN-012 — Users cannot tell what is consuming resources or why a tab slept

**Type:** Mixed.
**Mechanism:** Resource managers often act silently. Users see a reload or a slower tab without understanding the cause.
**Evidence:** Chrome shows per-tab memory and inactive-tab appearance [S2]; Firefox provides `about:unloads` for diagnostics [S10]. These are transparency features, but they are not universal.
**What is not established:** how much explanation users want and whether too much detail increases confusion.
**Validation:** usability test of a resource panel with three levels: summary, per-tab list, and policy explanation; measure comprehension and trust.
**Product implication:** show *why* a tab was suspended, what was protected, and how to keep it active. Prefer "NORT paused this tab because memory was low" over an opaque icon.

## 4. Hypotheses that are not yet supported

The following ideas may be valid, but the evidence reviewed does not establish them:

- Users will pay for a browser with better memory management.
- Users want a gaming mode or a "performance" mode with manual RAM limits.
- Users prefer a native UI over a web-based UI.
- Users want per-tab memory always visible.
- Users want AI features in the browser chrome.
- Users will accept more tab reloads in exchange for lower memory usage.
- A clean interface materially changes browser choice.
- Rust provides a measurable performance advantage for browser policy code.
- A CEF-based browser can match Chrome's extension compatibility closely enough for mainstream users.
- A thin Chromium fork is affordable for an independent team.

## 5. Validation plan

| Study | Method | Minimum sample / setup | Success signal |
|---|---|---|---|
| Tab-pressure behavior | Controlled workload on 8 GB and 16 GB Windows machines; 5/10/20/50 tabs; record input latency, tab-switch time, memory, reloads. | Same hardware, browser versions, network, and power plan; at least 5 repetitions per condition. | Active tab remains responsive; memory pressure falls without a reload storm. |
| Restore experience | Restore 10/25/50-tab sessions; measure first-tab interactive time, peak memory, and input latency during restore. | Fresh profile; same site set; cold and warm runs. | First tab usable quickly; background restore does not block input. |
| Discard/reload tolerance | Suspend and restore forms, long articles, video, web mail, dashboards, checkout. | Defined site matrix; record state loss and time to interactive. | No silent data loss; protected pages are not discarded. |
| Clean UI preference | Task-based usability test with clean vs feature-rich mock. | 8–12 participants is a starting point, not a prevalence study. | Users complete tasks without distraction; preference and trade-offs are recorded. |
| Privacy comprehension | Task-based test: find telemetry, clear site data, block microphone, disable crash reports. | 8–12 participants. | Most participants complete tasks without assistance. |
| Blocking compatibility | Compatibility suite with protection off/standard/aggressive. | Fixed site list covering login, playback, checkout, docs, web apps. | Breakage is detected and recoverable per site. |
| Resource reporting | Compare displayed numbers with OS/ETW metrics; comprehension test. | Same workload; multiple metric definitions. | Numbers are reproducible and users understand what they include. |
| Battery/energy | Power meter or ETW energy data on a fixed laptop. | Identical workload, brightness, network, power plan. | Measurable difference with no broken background work. |

## 6. What this register does not justify

- "Most users" or "X% of users" statements.
- A claim that memory is the primary reason users switch browsers.
- A claim that a clean UI or native UI will win market share.
- A claim that tab suspension is novel.
- A claim that a specific tab count is the right default for every machine.
- A claim that any competitor's vendor benchmark is independent.

These require the studies in section 5 and, for market sizing, a separate representative survey.
