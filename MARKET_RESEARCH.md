# Market Research — Evidence Review

**Status:** Mission 001 research review. This is not a representative user survey or an independent lab benchmark.
**Date:** 2026-11-17
**Scope:** Windows desktop browsers, with emphasis on memory and resource management, startup, session restore, interface quality, web compatibility, privacy, and engine maintenance.

## 1. Executive summary

1. **The supplied RAM numbers come from one consumer article, not a controlled cross-browser study.** They are useful as a signal that memory behavior differs between browsers and workloads. They are not universal facts about Chrome, Edge, Firefox, Brave, Opera, or Thorium.
2. **Every major competitor already ships some form of background-tab resource management.** Chrome has Memory Saver and Energy Saver, Edge has Sleeping Tabs and a performance detector, Firefox unloads tabs under critical memory pressure, Brave documents memory and energy savers, and Opera GX exposes resource limiters. NORT cannot differentiate on the mere existence of tab suspension.
3. **The strongest product opportunity is not a lower idle-memory number.** It is a more predictable, more transparent, and more responsive experience: fast first paint, progressive session restore, clear protection rules, understandable resource reporting, and a clean interface without promotions.
4. **"Feels faster" is multi-dimensional.** Startup, input latency, tab-switch latency, scroll smoothness, reload behavior, and recovery from memory pressure matter more to perceived speed than a single task-manager figure.
5. **The engine decision dominates the project's cost.** A CEF-based prototype is the realistic next experiment. A full Chromium fork is not credible for an independent project at this stage. CEF is not automatically the final product either: its extension and update limitations must be measured before NORT promises Chrome-like compatibility.
6. **The $500K–$1M annual Chromium-fork estimate is unverified and incomplete without a scope definition.** Published estimates for maintaining Chromium-scale infrastructure are far higher. A thin patch set, a full browser fork, and a hard fork of the platform are different projects with different costs.

## 2. Evidence standard and limitations

### 2.1 Claim status definitions

| Status | Meaning in this document |
|---|---|
| **Verified** | The feature or behavior is documented by the vendor, the Chromium project, Mozilla, Microsoft, Apple, or another primary source. The statement is limited to what that source supports. |
| **Partially verified** | The core claim is supported, but a material detail is missing, the measurement is not reproducible from the published method, or the claim is being generalized beyond its source. |
| **Unverified** | No adequate primary or independent source was found. The claim may be true, but it is not established here. |
| **Misleading or not comparable** | The claim combines incompatible metrics, omits essential context, or compares workloads that are not equivalent. |

### 2.2 Method used

- Traced the supplied numerical claims to their apparent origin.
- Read vendor support pages and engineering posts for Chrome, Edge, Firefox, Brave, Opera GX, and Safari.
- Read Chromium process-model, build, and release documentation.
- Read the Chromium Embedded Framework (CEF) repository and a CEF issue about extension support.
- Compared the published claims against what the sources actually measured or documented.
- Did **not** run a browser benchmark, mine a statistically representative review corpus, or survey users. Those gaps are listed in section 10.

### 2.3 Source hierarchy used

1. Primary vendor or project documentation.
2. Published engineering explanations with methodology.
3. Reproducible independent measurements with raw data.
4. Journalistic tests with disclosed method.
5. Community anecdotes and review-site sentiment, used only as directional signals.

### 2.4 Important limitation

Public review platforms are self-selected. A repeated complaint in reviews or forums does not establish prevalence. This document therefore separates **reproducible technical behavior** from **user preference** and does not assign review counts or population percentages.

## 3. Audit of the supplied claims

### 3.1 Qualitative claims

| Supplied claim | Status | What the evidence supports | Implication for NORT |
|---|---|---|---|
| Chrome has a large extension ecosystem and strong compatibility, but can consume considerable memory. | **Partially verified** | Chrome's extension platform and Chromium's web-platform compatibility are real strategic strengths. Chromium's multi-process architecture also has real memory overhead. "Strong compatibility" is not a universal guarantee for every site, and "considerable memory" is workload-dependent. | Compatibility is a high bar, not a checkbox. Extension parity is an engine-selection issue, not a UI feature. |
| Edge Sleeping Tabs demonstrates the value of background-tab suspension. | **Verified feature; partially verified benefit** | Microsoft documents Sleeping Tabs and a performance detector. Microsoft's 2022 vendor post claimed up to about 85% memory and 99% CPU savings per sleeping tab, but the post does not provide an independent, reproducible methodology. | Suspension can help, but vendor savings claims must not be repeated as NORT results. Measure on NORT's own workloads. |
| Brave's ad and tracker blocking may reduce unnecessary page work. | **Partially verified** | Brave Shields block ads and trackers by default. Blocking requests can reduce network, CPU, and memory work on ad-heavy pages. The size of the effect depends on the site, the filter lists, and whether blocking breaks the page. | Protection can improve efficiency, but aggressive blocking creates compatibility risk. Any NORT protection feature needs an on/off compatibility test set. |
| Opera's integrated features can increase complexity. | **Unverified as a user-impact claim; feature set verified** | Opera GX documents RAM, CPU, and network limiters plus integrated gaming and communication features. Whether that feels complex is a preference, not a measured outcome. | Feature breadth is not automatically valuable. NORT should default to a clean surface and make advanced controls discoverable. |
| Firefox offers an alternative engine and privacy-oriented customization. | **Verified** | Firefox uses Gecko, not Chromium, and documents privacy controls, customization, and tab unloading. Performance and site compatibility vary by workload. | A second engine is a strategic alternative, but it does not remove the need for compatibility testing or a browser shell. |
| Safari demonstrates strong integration with Apple hardware. | **Verified as vendor positioning; not comparable to Windows** | Apple states that Safari is developed specifically for Apple devices and claims battery and performance advantages. Apple's published footnotes describe Apple-controlled tests on Apple hardware, including prerelease software. | Safari is a useful benchmark for energy-aware design, but its results cannot be transferred to Windows or used as a cross-platform ranking. |
| Maintaining a Chromium fork requires substantial continuous engineering and security-update work. | **Verified direction; cost estimates vary** | Chromium is a large, fast-moving codebase. Chrome moved to a two-week stable cycle starting with Chrome 153 in September 2026. Security patches, build infrastructure, and release engineering are permanent costs. | Do not start with a fork. Treat fork maintenance as a funded product capability, not a side effect of wanting control. |
| NORT could differentiate through predictable memory management, progressive restoration, a clean interface, and transparent resource reporting. | **Hypothesis** | These are plausible differentiators, but no user study in this review proves that users will choose NORT for them. Competitors already offer pieces of each. | Validate the combination with prototypes and user testing before building a brand promise around it. |

### 3.2 The supplied RAM numbers

The figures match a MakeUseOf article published on **2025-08-13**: “Switch to These Lightweight Browsers That Don't Slow Down Your PC Like Chrome” [S1]. The article reports the following values for a 15-tab test:

| Browser | Reported memory | Difference from Chrome (descriptive) | Status | Main caveat |
|---|---:|---:|---|---|
| Chrome | 5,737 MB | baseline | **Partially verified** | One article, one machine, one workload. |
| Edge | 4,653 MB | about 18.9% lower | **Partially verified** | Same caveat; Edge build and settings are not fully disclosed. |
| Firefox | 4,755 MB | about 17.1% lower | **Partially verified** | Different engine and process model; not directly comparable without method details. |
| Brave | 3,329 MB | about 42.0% lower | **Partially verified** | Brave's Shields settings and filter lists are not fully described. |
| Opera | 6,141 MB | about 7.0% higher | **Partially verified** | The article itself calls Opera an outlier. |
| Thorium | 3,101 MB | about 45.9% lower | **Partially verified** | Thorium is a niche Chromium fork; its build configuration may differ materially. |

The percentages above are arithmetic derived from the article's reported values. They are **not** causal claims and must not be presented as NORT benchmark results.

#### What the article discloses

- A 15-tab workload.
- A fresh restart before measurement.
- Extensions disabled.
- Measurement via PowerShell.
- Three readings averaged.

#### What is missing or unclear

- Exact hardware, CPU, RAM, storage, and Windows build.
- Exact browser versions and build channels.
- The exact 15 sites and whether they were logged in, playing media, or running web apps.
- Whether the measurement was working set, private bytes, commit, or a sum of process working sets.
- How shared memory was handled. Summing per-process working sets can double-count shared pages.
- Whether GPU process memory was included.
- Whether the browsers used the same hardware acceleration, background settings, and tab-discard policies.
- The variance between the three readings.

**Conclusion:** the numbers are **partially verified as a published test**, but **not comparable enough** to support a general ranking. They should be cited only with the article, date, workload, and methodology caveats.

### 3.3 The Chromium-fork cost claim

The supplied estimate of **$500K–$1M per year** was not traced to a primary source. It is **unverified** as stated.

Published estimates for Chromium-scale work are much larger:

- The Open Web Advocacy analysis estimates roughly **$1 billion annually** to maintain and advance the Chromium platform [S15].
- The same analysis describes hard-forking Chromium as likely costing **hundreds of millions to low billions annually**, while still being cheaper than building a new engine from scratch.

These are estimates, not invoices, and they refer to different scopes. A small patch set on top of Chromium is not the same as a hard fork or a full independent browser. The honest conclusion is:

- A **thin, well-scoped patch set** may be maintainable by a small team for a limited period, but it still requires Chromium builds, security tracking, and release engineering.
- A **full browser fork** with extension parity, media/DRM, updates, and security response is a major ongoing engineering organization, not a $500K line item.
- NORT should not budget or plan a fork from the supplied figure.

## 4. Competitor profiles

### 4.1 Google Chrome

**Positioning:** Broad compatibility, extension ecosystem, Google account integration, frequent updates.

**Verified strengths**

- Chromium's multi-process architecture and Site Isolation are documented by the Chromium project [S12].
- Chrome exposes Memory Saver with Moderate, Balanced, and Maximum deactivation levels, plus Energy Saver and Preload Pages controls [S2].
- Chrome protects active audio/video, screen sharing, page notifications, active downloads, partially filled forms, pinned tabs, and connected USB/Bluetooth devices from deactivation [S2].
- Chrome's extension platform is a major ecosystem and a compatibility target for web apps and extensions [S22].

**Verified weaknesses and trade-offs**

- Chromium's process model has real per-process overhead; the exact memory cost depends on sites, extensions, and process count.
- Discarding a tab frees memory but imposes a reload cost when the user returns. Chrome's own documentation notes that inactive tabs reload automatically [S2].
- Chrome's release cadence is now two weeks for stable, which raises the bar for any downstream fork or embedder [S14].

**NORT implication:** Chrome is the compatibility baseline, not a strawman. NORT must be honest about where it is not equivalent, especially extensions, DRM, and update responsiveness.

### 4.2 Microsoft Edge

**Positioning:** Windows integration, enterprise management, productivity features, Sleeping Tabs, performance detector.

**Verified strengths**

- Edge documents Sleeping Tabs and a performance detector for identifying resource-heavy tabs [S4].
- Microsoft's 2022 Edge 100 post claimed that sleeping tabs can save up to about **85% memory and 99% CPU per sleeping tab** [S5]. This is a vendor claim; the post does not provide an independent, reproducible protocol.
- Edge exposes enterprise policies for promotional and recommendation content, including `PromotionalTabsEnabled` and `ShowRecommendationsEnabled` [S19][S20]. The existence of these controls shows that vendors and administrators treat promotional surfaces as something users may want to suppress.

**Verified weaknesses and trade-offs**

- The feature surface is broad, and Microsoft itself provides policies to suppress some recommendations and promotions.
- Sleeping tabs can still reload pages and lose in-page state unless the engine preserves it.
- Windows integration is real, but it also creates coupling to Microsoft's release and policy decisions.

**NORT implication:** NORT should match the *safety* of Sleeping Tabs, not just the sleep timer. It should also treat "no promotions by default" as a product principle that is visible in the UI and settings.

### 4.3 Mozilla Firefox

**Positioning:** Independent Gecko engine, privacy controls, customization, open-source governance.

**Verified strengths**

- Firefox's tab unloading is deliberately conservative: starting with Firefox 93, it monitors system memory and unloads memory-heavy, inactive tabs only when memory is critically low and a crash is imminent [S10].
- On Windows, Firefox uses the OS memory-resource notification and checks commit space, not just physical memory [S10].
- Firefox unloads tabs in least-recently-used order and gives extra weight to tabs playing sound, using picture-in-picture, pinned tabs, and tabs using WebRTC [S10].
- Unloaded tabs remain in the tab bar and restore scroll position and form data in the same way as a session restore [S10].
- Firefox documents manual tab unloading and the `about:unloads` diagnostic page [S11].

**Verified weaknesses and trade-offs**

- Automatic unloading is a last-resort crash-avoidance mechanism, not a general performance mode.
- Firefox's own engineers reported that average browser memory **increased** after tab unloading shipped, because sessions that would previously have crashed now survived longer [S10]. This is survivorship bias, and it is a warning for any NORT memory metric.
- The Gecko engine is not Chromium; extension compatibility and site behavior differ from Chrome.

**NORT implication:** Firefox provides the best public example of a conservative, protected, LRU-based unloading policy. NORT should copy the *safety reasoning*, not the exact thresholds. It should also measure crash rate and session survival, not just average memory.

### 4.4 Brave

**Positioning:** Chromium-based browser with built-in Shields, privacy defaults, and memory/energy saver features.

**Verified strengths**

- Brave Shields block ads and trackers by default and expose per-site controls [S7].
- Brave documents Memory Saver and Energy Saver features [S6].
- Blocking third-party requests can reduce page work on ad-heavy sites, although the effect is site-dependent.

**Verified weaknesses and trade-offs**

- Aggressive blocking can break sites, logins, video players, and payment flows. The correct comparison is protection on versus off on the same compatibility suite.
- Brave is still Chromium-based, so it inherits Chromium's process model and update burden.
- The MakeUseOf result for Brave is not enough to establish a general memory advantage, because Shields settings and site mix were not fully disclosed.

**NORT implication:** privacy protection is a credible feature, but it must be compatibility-tested and user-controllable. Do not promise "faster because it blocks ads" without measuring the workload.

### 4.5 Opera and Opera GX

**Positioning:** Chromium-based browser with integrated tools, customization, and gaming-oriented controls.

**Verified strengths**

- Opera GX documents GX Control, which lets users limit RAM, CPU, and network usage [S8].
- Opera GX integrates gaming and communication features such as Twitch and Discord, plus mods and an ad blocker [S8].

**Verified weaknesses and trade-offs**

- Integrated features increase surface area, update complexity, and potential for UI clutter.
- Resource limiters can be useful, but aggressive limits can degrade the browsing experience if they are not tied to actual system pressure.
- The claim that Opera's feature set "increases complexity" is a user-preference hypothesis, not a measured outcome.

**NORT implication:** explicit resource controls are valuable, but they should be predictable and explain their trade-offs. A small number of well-understood modes is better than a large control panel with unclear effects.

### 4.6 Apple Safari

**Positioning:** Apple-only browser, deep OS/hardware integration, privacy, energy efficiency.

**Verified strengths**

- Apple states that Safari is built specifically for Apple devices and claims leading battery life and performance [S9].
- Apple's published footnote describes battery testing on MacBook Air M5 systems with prerelease Safari 27 and Chrome 151, streaming 1080p video on battery, and claims up to five more hours of streaming than Chrome and up to 18 hours of video streaming [S9].
- Safari documents per-tab process isolation, Intelligent Tracking Prevention, profiles, Tab Groups, and App Store-distributed extensions [S9].

**Verified weaknesses and trade-offs**

- These are vendor claims on Apple hardware, often with prerelease software. They are not a Windows comparison and should not be presented as one.
- Safari is not available on Windows, so its platform integration cannot be copied directly.
- Apple's extension model differs from Chrome's.

**NORT implication:** Safari is a benchmark for energy-aware design and OS integration, not a feature checklist for Windows. Any battery claim for NORT must be measured on Windows hardware with a power meter or ETW-based energy data.

### 4.7 Thorium

**Positioning:** Niche Chromium fork marketed for performance.

**What is verified**

- Thorium is a Chromium-based browser project.
- The MakeUseOf article reported 3,101 MB for Thorium in its 15-tab test [S1].

**What is not verified**

- The exact build flags, compiler optimizations, process model, extensions, and settings used in that test.
- Whether the result generalizes to other hardware, sites, or workloads.
- The project's security-update cadence and long-term maintenance capacity.

**NORT implication:** a lower number from a niche fork is a hypothesis to investigate, not a proven engine advantage. Build flags and default settings can change both memory and compatibility.

## 5. Technical findings that matter

### 5.1 "Tab suspension" is several different mechanisms

The industry uses overlapping terms. They are not equivalent:

| Mechanism | What it typically does | Memory effect | User-visible cost |
|---|---|---|---|
| **Freeze** | Pauses JavaScript/timers for a background page while keeping the renderer and much of its memory. | Modest | Usually fast resume; some pages may behave oddly if they assume timers run. |
| **Discard / unload** | Destroys the renderer/page state and reloads on return. | Large | Reload time, possible loss of in-page state, scroll/form restoration depends on the engine. |
| **Sleep** | Vendor term for a policy that may freeze or discard after an inactivity period. | Varies | Reload or resume delay; vendor-specific protections. |
| **Process kill** | Terminates a process without engine cooperation. | Large but unsafe | Data loss, crashes, broken downloads/audio. NORT must not do this. |

Chrome's Memory Saver deactivates inactive tabs and reloads them when accessed [S2]. Firefox unloads tabs under critical memory pressure and restores them on selection [S10]. Edge's Sleeping Tabs is a vendor policy with its own protections [S4][S5]. NORT's Feather Engine must state which mechanism it is using at each lifecycle transition; "suspend" alone is too vague.

### 5.2 Memory pressure is not one number

Relevant Windows signals include:

- **Available physical memory.** Low physical memory can cause paging and slowdown.
- **Commit space / commit charge.** Windows does not overcommit in the way Linux does; a process can fail to allocate even when physical memory looks available. Firefox's engineers found commit-space checks essential for predicting real out-of-memory risk [S10].
- **Working set.** The physical pages currently associated with a process. It includes shared pages.
- **Private bytes.** Memory private to a process; it excludes shared pages but is not a complete picture of total system pressure.
- **GPU memory.** Often reported separately and not comparable to CPU-side working set.
- **Process count and shared pages.** Summing per-process working sets can double-count shared code and data.

A product that displays a single "NORT uses X MB" number without defining the metric is likely to mislead users. Chrome exposes per-tab memory usage, but even that needs a metric definition [S2].

### 5.3 Firefox's survivorship-bias lesson

Mozilla reported that average browser memory increased after tab unloading shipped, because sessions that would previously have crashed now survived and continued to consume memory [S10]. This is not a failure of tab unloading; it is a measurement trap.

For NORT, the implications are:

- Do not evaluate Feather Engine only by average memory.
- Track crash rate, out-of-memory events, session survival, reload frequency, and user-visible latency.
- A policy that lowers average memory by crashing or prematurely discarding tabs is worse, not better.
- Report the workload and the survival criteria alongside the memory number.

### 5.4 Session restore is a scheduling problem

Restoring a large session can recreate the same memory spike the user was trying to escape. A progressive restore policy should:

- Restore the selected tab first.
- Restore visible/recent tabs next.
- Keep background tabs as lightweight placeholders with title, favicon, and URL.
- Load background tabs on demand or under a budget.
- Yield to user input and navigation.
- Never delete the saved session because one tab failed to restore.

This is a product-level scheduling problem, not something the engine solves automatically. It belongs in the Rust coordination layer.

### 5.5 Extensions are an engine-control problem

Chromium extensions can use privileged APIs, content scripts, background workers, and UI surfaces. CEF's Alloy-style runtime blocks `chrome://extensions`, and extension functionality that requires Chrome UI is not supported in Alloy style. A windowed Chrome-style CEF browser can load `chrome://extensions`, but that is not the same as full Chrome Web Store parity [S17].

Therefore:

- "Supports Chrome extensions" is not a binary claim.
- NORT must define a target: no extensions, a curated allowlist, unpacked developer extensions, or full Chrome Web Store compatibility.
- Full parity likely requires the Chrome browser layer and a Chromium build, not just CEF embedding.
- Extension support increases attack surface and update complexity.

### 5.6 Update cadence is a product constraint

Chrome moved to a two-week stable release cycle starting with Chrome 153 in September 2026; Extended Stable remains on an eight-week cadence [S14]. Any downstream browser, embedder, or fork must track security fixes against that cadence.

CEF releases track Chromium milestones, but an embedder still needs a plan for:

- Monitoring Chromium and CEF security advisories.
- Pinning a known-good version.
- Rebuilding or updating when a critical vulnerability is fixed.
- Testing the update against NORT's patches and UI.
- Shipping a signed update to users.

This is a permanent operational cost, even if NORT never forks Chromium.

### 5.7 Media, codecs, and DRM are compatibility gates

A browser that cannot play protected video, or that lacks the codecs users expect, will fail ordinary compatibility tests. CEF and custom Chromium builds may have different codec and DRM configurations from Chrome. Licensing, build flags, and component updates must be verified before NORT claims media compatibility. This review did not validate a specific CEF build's codec or Widevine support, so it remains an open engineering question.

### 5.8 Native versus web-based browser UI

A web-based UI can be faster to design, but it adds a second rendering engine and its own memory/startup cost. A native Windows shell has better potential for instant startup, OS accessibility, and input fidelity, but it costs more engineering time and requires careful composition with the embedded browser content.

This is an architecture decision, not a market fact. It is evaluated in [ARCHITECTURE.md](ARCHITECTURE.md).

## 6. User pain themes

> **Evidence note:** these themes are directional. They come from vendor documentation, public engineering posts, and community discussions encountered during this review. They are not prevalence estimates, and no review counts are asserted.

| Theme | Type | Evidence | Confidence | Linked requirements |
|---|---|---|---|---|
| Many open tabs make the browser feel sluggish and memory-heavy. | Reproducible technical mechanism plus preference | Chromium's multi-process model and per-tab memory; every major browser ships tab resource controls [S2][S4][S10]. | **High** for the mechanism; **medium** for prevalence. | PERF-001, TAB-001, FEATHER-001 |
| Background tabs consume memory and CPU even when the user is not looking at them. | Reproducible technical mechanism | Vendor tab-sleeping/unloading features exist because background work is real [S2][S4][S10]. | **High** for the mechanism; **medium** for user impact. | FEATHER-002, FEATHER-003 |
| Restoring a large session makes startup slow and can trigger another memory spike. | Reproducible technical mechanism | Session restore recreates pages and processes; vendors provide restore settings. No controlled NORT measurement yet. | **Medium** | RESTORE-001, RESTORE-002, RESTORE-004 |
| Discarding tabs causes reload delays and can lose in-page state. | Reproducible technical trade-off | Chrome reloads deactivated tabs; Firefox documents scroll/form restoration; users complain about reloads in public discussions. | **High** for the trade-off; **medium** for frequency. | TAB-004, TAB-005, TAB-009 |
| Browser UI feels cluttered or promotional. | Preference, with vendor evidence | Edge exposes policies to suppress promotional/recommendation content [S19][S20]. | **Medium** | UX-001, UX-002 |
| Privacy controls are hard to understand. | Preference and usability hypothesis | Vendors document many separate privacy controls; no usability study was run here. | **Low–medium** | PRIV-002, PRIV-003 |
| Aggressive ad/tracker blocking breaks websites. | Reproducible technical trade-off | Brave Shields can be adjusted per site; blocking can affect logins, players, and payments [S7]. | **Medium** | COMP-003, PRIV-004 |
| Resource figures shown by browsers are confusing or misleading. | Reproducible measurement problem | Working set, private bytes, commit, shared memory, and GPU memory are different metrics [S2][S10]. | **High** for metric ambiguity; **medium** for user confusion. | PERF-003, UX-005 |
| Battery/energy use matters on laptops. | Preference plus measurable technical outcome | Chrome, Edge, Brave, and Safari all ship energy-related features or claims [S2][S4][S6][S9]. | **Medium** | PERF-006, FEATHER-007 |
| Forced features, recommendations, or AI surfaces distract from browsing. | Preference | Vendor policies exist for some recommendation surfaces; community sentiment is not representative. | **Low–medium** | UX-001, UX-004 |

### 6.1 Reproducible technical problems versus preferences

**Reproducible technical behaviors**

- Background tabs can consume CPU and memory.
- Discarding a tab frees memory but imposes a reload cost.
- Summing per-process working sets can double-count shared memory.
- Commit-space exhaustion can cause allocation failures even when physical memory looks available.
- Aggressive content blocking can break site functionality.
- CEF's Alloy runtime does not support extension UI or `chrome://extensions`.

**Preferences or hypotheses that require user research**

- "The UI feels cluttered."
- "Privacy controls are hard to understand."
- "The browser feels faster" with a particular tab policy.
- "Users want a gaming mode."
- "Users will pay for a cleaner browser."
- "Users prefer native UI over web UI."

These are legitimate product questions, but they are not established by the sources reviewed here.

## 7. Positive user experiences worth preserving

| Browser | Documented positive experience | Evidence status | What NORT can learn |
|---|---|---|---|
| Chrome | Broad extension ecosystem and web compatibility; familiar profile/sync model. | Verified ecosystem; compatibility is workload-dependent. | Compatibility and extension trust are hard to replace. Do not promise parity without an engine plan. |
| Edge | Sleeping Tabs and a performance detector; deep Windows/enterprise integration. | Verified feature; savings claims are vendor-provided. | Resource controls should be visible, safe, and manageable. |
| Firefox | Independent engine, privacy controls, conservative tab unloading, manual unload tools. | Verified. | A conservative, well-explained policy can be a trust feature. |
| Brave | Built-in Shields and per-site controls; memory/energy saver options. | Verified features; performance effect is workload-dependent. | Privacy protection should be controllable and compatibility-tested. |
| Opera GX | Explicit RAM/CPU/network limiters and gaming-oriented integrations. | Verified feature set. | Users value control, but too many controls can become complexity. |
| Safari | Strong battery positioning, Apple-device continuity, privacy features, per-tab process isolation. | Vendor claims and documented features; Apple-only. | Energy efficiency and OS integration are product-level advantages, not just engine features. |
| Thorium | Niche performance positioning in one consumer test. | Partially verified; build details unknown. | Build configuration can matter, but it is not a substitute for a maintenance plan. |

## 8. Opportunities for NORT

These are hypotheses for validation, not proven market gaps.

| Opportunity | Why it matters | Evidence | Risk |
|---|---|---|---|
| **Predictable tab lifecycle** | Users can understand why a tab is active, recent, suspended, or restoring, and what is protected. | Competitors have policies, but their rules are not always visible or explainable [S2][S4][S10]. | Complexity; users may not care about the model. |
| **Progressive restore** | The first tab is usable quickly; the rest of the session fills in without a startup spike. | Restoring many pages recreates work; no controlled NORT measurement yet. | Placeholder tabs can feel broken if not designed well. |
| **Native responsiveness** | The shell responds immediately even when web content is busy. | Native UI can avoid a second web runtime, but this is an architectural hypothesis. | Engineering cost; accessibility and IME must be validated. |
| **Clean defaults** | No promotions, recommendations, or forced features in the browsing surface. | Edge provides policies to suppress some promotional content [S19][S20]. | Users may expect some conveniences; "clean" must not mean "missing." |
| **Transparent resource reporting** | Show defined metrics and explain what NORT is doing, without a misleading single total. | Memory metrics are easy to misinterpret [S2][S10]. | Users may find detailed metrics confusing; simplify with drill-down. |
| **Compatibility-first performance** | Never fake features or disable security to win a benchmark. | Chromium compatibility and sandboxing are core expectations [S12]. | Slower to ship than aggressive hacks; trust is the payoff. |
| **Constrained-device mode** | A mode tuned for 4–8 GB machines and low commit space. | Firefox's commit-space experience shows physical memory alone is insufficient [S10]. | Risk of over-aggressive discarding and reload storms. |
| **Privacy by design** | Local-by-default diagnostics, opt-in crash reports, no undisclosed telemetry. | Vendors face trust issues; NORT has no installed base to lose. | A Chromium-based engine may make network calls that must be audited and disabled where appropriate. |

**Important:** None of these opportunities is defensible on its own. Competitors can copy a tab timer or a clean settings page. NORT's potential advantage is the combination of a fast native shell, a conservative and explainable lifecycle policy, and a compatibility-first engineering culture. That combination must be demonstrated, not asserted.

## 9. Threats and counterarguments

1. **"Another Chromium browser with a memory saver."** This is the default market reaction. NORT must show a measurable user experience difference, not just a feature list.
2. **"Chrome already does this."** Chrome, Edge, Firefox, Brave, and Opera all have resource features. NORT's differentiation must be predictability, transparency, restore quality, and responsiveness.
3. **"Your benchmark is rigged."** Any performance claim will be challenged. Publish hardware, versions, workload, raw data, and metric definitions. Do not compare unlike metrics.
4. **"Extensions don't work."** If NORT uses CEF with Alloy style, this criticism may be correct for many extensions. Decide the extension target before marketing compatibility.
5. **"It is not safe."** A browser is a security-critical product. Sandboxing, Site Isolation, update response, and vulnerability disclosure are non-negotiable.
6. **"It will be abandoned."** A Chromium-based browser needs a credible update plan. Two-week upstream releases make ad-hoc maintenance untenable.
7. **"It is just a skin."** A native shell and a policy layer are not enough if the engine integration is shallow. The product must own session restoration, lifecycle policy, diagnostics, and update operations.

## 10. Research gaps and next studies

The following work was **not** completed in Mission 001:

- A statistically structured review-mining study with source sampling, coding rules, and inter-rater checks.
- A reproducible independent benchmark of Chrome, Edge, Firefox, Brave, Opera, Thorium, and Safari on identical Windows hardware.
- A user study of 4 GB, 8 GB, and 16 GB machine owners, including tab habits and tolerance for reload delays.
- An extension-usage survey and a concrete extension compatibility target.
- A DRM/codec/Widevine validation of a specific CEF build.
- A battery/energy measurement on Windows laptops.
- An accessibility and IME evaluation of the proposed native shell.
- A vendor quote or bottom-up engineering estimate for a thin Chromium patch set versus a full fork.
- A pricing and willingness-to-pay study.

These gaps should be closed before NORT makes strong market, performance, or compatibility claims.

## 11. Source register

All URLs were accessed on **2026-11-17** unless a publication date is given.

| ID | Source | Publisher | Date | URL | Used for |
|---|---|---|---|---|---|
| S1 | “Switch to These Lightweight Browsers That Don't Slow Down Your PC Like Chrome” | MakeUseOf | 2025-08-13 | https://www.makeuseof.com/lightweight-browsers-faster-than-chrome/ | Origin of the supplied 15-tab RAM figures and disclosed method. |
| S2 | “Personalize Chrome performance” | Google Chrome Help | Accessed 2026-11-17 | https://support.google.com/chrome/answer/12929150?hl=en | Memory Saver levels, protected activities, Energy Saver, Preload Pages, per-tab memory display. |
| S3 | “Memory Saver and Energy Saver mode” | Chrome for Developers | Accessed 2026-11-17 | https://developer.chrome.com/blog/memory-and-energy-saver-mode | Chrome 108 behavior and web-developer implications. |
| S4 | “Learn about performance features in Microsoft Edge” | Microsoft Support | Accessed 2026-11-17 | https://support.microsoft.com/en-us/edge/learn-about-performance-features-in-microsoft-edge | Sleeping Tabs and performance detector. |
| S5 | “Sleeping Tabs in Edge 100: improvements” | Microsoft Edge Blog | 2022-04-07 | https://blogs.windows.com/msedgedev/2022/04/07/sleeping-tabs-edge-100-improvements/ | Vendor claim of up to ~85% memory and ~99% CPU savings per sleeping tab. |
| S6 | “How do I use the Memory and Energy Saver features in Brave?” | Brave Support | Accessed 2026-11-17 | https://support.brave.app/hc/en-us/articles/13383683902733-How-do-I-use-the-Memory-and-Energy-Saver-features-in-Brave | Brave memory/energy saver features. |
| S7 | “Brave Shields — Blocking Ads, Trackers & more” | Brave | Accessed 2026-11-17 | https://brave.com/shields/ | Built-in Shields and per-site protection. |
| S8 | “GX Control” | Opera GX | Accessed 2026-11-17 | https://www.opera.com/gx/features/gx-control | RAM, CPU, and network limiters; integrated features. |
| S9 | “Safari” | Apple | Accessed 2026-11-17 | https://www.apple.com/safari/ | Apple's battery/performance positioning, per-tab process isolation, privacy features, and vendor test footnotes. |
| S10 | “Tab Unloading in Firefox 93” | Mozilla Hacks | 2021-10-05 | https://hacks.mozilla.org/2021/10/tab-unloading-in-firefox-93/ | Conservative unloading policy, commit-space checks, LRU, protections, scroll/form restoration, survivorship bias. |
| S11 | “Unload inactive tabs to save system memory in Firefox” | Mozilla Support | Accessed 2026-11-17 | https://support.mozilla.org/en-US/kb/unload-inactive-tabs-save-system-memory-firefox | Automatic tab unloading and `browser.tabs.unloadOnLowMemory`. |
| S12 | “Process Model and Site Isolation” | Chromium Project | Accessed 2026-11-17 | https://chromium.googlesource.com/chromium/src/+/main/docs/process_model_and_site_isolation.md | Chromium multi-process model and Site Isolation. |
| S13 | “Checking out and Building Chromium for Windows” | Chromium Project | Accessed 2026-11-17 | https://chromium.googlesource.com/chromium/src/+/main/docs/windows_build_instructions.md | 8 GB minimum RAM, 16+ GB recommended, 100 GB free disk, Visual Studio 2026. |
| S14 | “Chrome is moving to a two-week release cycle” | Chrome for Developers | 2026-03-03 | https://developer.chrome.com/blog/chrome-two-week-release | Two-week stable cadence starting with Chrome 153 in September 2026; Extended Stable remains eight weeks. |
| S15 | “Break Google's Search Monopoly without Breaking the Web” | Open Web Advocacy | Accessed 2026-11-17 | https://open-web-advocacy.org/blog/break-googles-search-monopoly-without-breaking-the-web/ | Estimate of ~$1B annually to maintain/advance Chromium; hard-fork cost of hundreds of millions to low billions annually. |
| S16 | Chromium Embedded Framework repository | CEF Project | Accessed 2026-11-17 | https://github.com/chromiumembedded/cef | CEF as an embedder of Chromium; build/release model. |
| S17 | “Support of chrome://extensions for Alloy-Style” (issue #3859) | CEF Project | 2024-12-18 | https://github.com/chromiumembedded/cef/issues/3859 | Alloy-style blocks `chrome://extensions`; extension UI requires a Chrome-style window. |
| S18 | “Quality of Service” | Microsoft Learn | Updated 2025-07-14 | https://learn.microsoft.com/en-us/windows/win32/procthread/quality-of-service | Windows QoS/EcoQoS facilities and scheduling/power implications. |
| S19 | “PromotionalTabsEnabled” | Microsoft Edge Enterprise | Accessed 2026-11-17 | https://learn.microsoft.com/en-us/deployedge/microsoft-edge-policies/promotionaltabsenabled | Enterprise control for full-tab promotional content. |
| S20 | “ShowRecommendationsEnabled” | Microsoft Edge Enterprise | Accessed 2026-11-17 | https://learn.microsoft.com/en-us/deployedge/microsoft-edge-policies/showrecommendationsenabled | Control for recommendation prompts. |
| S21 | Chromium Dash release schedule | Chromium Project | Accessed 2026-11-17 | https://chromiumdash.appspot.com/schedule | Release schedule reference. |
| S22 | Chrome Extensions documentation | Chrome for Developers | Accessed 2026-11-17 | https://developer.chrome.com/docs/extensions/ | Chrome extension platform and APIs. |
| S23 | CEF General Usage documentation | CEF Project | Accessed 2026-11-17 | https://chromiumembedded.github.io/cef/general_usage | CEF architecture, processes, and application structure. |

## 12. Claims NORT will not make without new evidence

- “NORT uses X% less RAM than Chrome.” No NORT benchmark exists.
- “NORT is faster than Chrome/Edge/Firefox.” No NORT benchmark exists.
- “NORT supports Chrome extensions.” No compatibility target or test has been completed.
- “NORT is more private.” No network-call audit or privacy review has been completed.
- “NORT is safer.” No security review or threat model has been completed.
- “NORT starts in X seconds.” No startup measurement exists.
- “NORT is lighter because it uses Rust.” Rust is not an engine, and language choice alone does not determine browser memory or speed.
- “Chromium fork maintenance costs $500K–$1M per year.” The source and scope were not established; published estimates for Chromium-scale work are much higher.
