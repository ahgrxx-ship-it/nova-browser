# Benchmark Plan and Protocol

**Status:** No benchmark results exist yet. Do not present targets, simulations, vendor claims, or one-off observations as measured NOVA results.
**Date:** 2026-11-17
**Related:** [PRODUCT_REQUIREMENTS.md](PRODUCT_REQUIREMENTS.md), [ARCHITECTURE.md](ARCHITECTURE.md), [MARKET_RESEARCH.md](MARKET_RESEARCH.md).

## 1. Purpose

NOVA's promise is that a modest Windows PC **feels faster while browsing**. That claim can only be supported by repeatable measurements of startup, input responsiveness, tab switching, restore, memory pressure, stability, and energy.

This document defines:

- What to measure.
- How to measure it.
- What may not be compared.
- How to report results honestly.

It does not contain results. The first baseline is a Phase 1 deliverable.

## 2. Non-negotiable benchmark rules

1. **Same machine, same OS build, same power plan, same network, same workload, same extension set.** If a variable cannot be held constant, record it and explain the limitation.
2. **Record exact browser, engine, and build versions.** "Latest Chrome" is not a version.
3. **Separate cold start, warm start, and restore.** They measure different things.
4. **Repeat every condition and report median plus spread.** A single run is an anecdote.
5. **Define every memory metric.** Working set, private bytes, commit, shared, and GPU are not interchangeable.
6. **Do not double-count shared memory.** Summing per-process working sets overstates unique memory.
7. **Measure the cost of memory savings.** A discard that causes a reload storm is not a win.
8. **Never disable sandboxing or Site Isolation to improve a result.** Such a result is invalid.
9. **Label vendor claims as vendor claims.** Do not turn "up to 85%" into "NOVA saves 85%."
10. **Publish the method and raw data** for any public performance claim.
11. **Report failures and crashes.** Hiding them invalidates the comparison.
12. **Do not compare different site mixes, extensions, or account states as if they were equivalent.**

## 3. Reference environments

At minimum, test on three Windows configurations matching the target audience:

| Class | RAM | CPU | Storage | Purpose |
|---|---|---|---|---|
| Constrained | 4 GB | Modest dual/quad-core | SSD | Minimum viable experience; pressure behavior. |
| Mainstream | 8 GB | Common laptop/desktop | SSD | Primary target. |
| Comfortable | 16 GB | Common laptop/desktop | SSD | Headroom and large-session behavior. |

Record:

- Windows edition, version, build, and update state.
- CPU model, core count, base/boost clocks, and power limits.
- RAM size, speed, and channel configuration.
- Storage model and free space.
- GPU model and driver version.
- Display resolution, refresh rate, and scaling.
- Power plan and battery/AC state.
- Windows Defender/antivirus and indexing state.
- Background applications and startup items.
- Network type, link speed, latency, and DNS.
- Browser versions and build channels.
- Extension list and versions.
- Relevant flags or enterprise policies.

A virtual machine may be used for destructive memory-pressure tests, but publish that it is a VM and do not mix VM and physical-machine results.

## 4. Metric definitions

### 4.1 Startup

**Cold start:** launch with no NOVA/Chrome/Edge browser process running, using a profile that has not been used since the last full exit. State whether the OS file cache was cleared; if not, call it "cold-ish" rather than "cold."

**Warm start:** full exit, then relaunch with the same profile and warm OS cache.

**Measured milestones:**

- Process creation.
- Browser process initialized.
- Address bar visible.
- Address bar accepts input.
- First tab first contentful paint.
- Session restore complete (if applicable).

**Primary metric:** process creation to address bar accepting input.

**Secondary metric:** process creation to selected tab first contentful paint.

Use instrumentation or ETW; do not rely on a stopwatch. Report at least 10 runs per condition.

### 4.2 Navigation

- Input event to navigation start.
- Navigation start to first byte.
- First byte to first contentful paint.
- First contentful paint to load event.
- Time to interactive where measurable.

Use a controlled local server or a fixed network profile for page-load comparisons. Record the exact URLs and server behavior. Network variability must be reported, not averaged away.

### 4.3 Tab switching

- Input event timestamp.
- Tab-strip visual feedback.
- First frame of the target tab.
- Time to interactive for a suspended tab.

Report p50, p95, and p99 over at least 50 switches per condition. Separate:

- Loaded tab.
- Frozen tab.
- Discarded/suspended tab requiring reload.
- Tab with active media.
- Tab under memory pressure.

### 4.4 Memory

Record these separately:

| Metric | Definition | Notes |
|---|---|---|
| **Working set** | Physical pages currently associated with a process. | Includes shared pages. Not additive across processes without correction. |
| **Private working set** | Resident pages private to a process. | Better for approximate additive comparisons; still not a total system measure. |
| **Private commit** | Committed virtual memory private to a process. | Relevant to commit-space pressure. |
| **System commit** | Total committed virtual memory and available commit. | Windows can fail allocations when commit is exhausted even if physical memory looks free. |
| **Available physical memory** | Memory currently available to the system. | Changes with caching and other applications. |
| **GPU memory** | Dedicated/shared GPU memory where measurable. | Not comparable to CPU working set. |
| **Shared memory** | Pages shared between processes. | Do not count once per process and call it unique. |

Sampling points:

- After a defined settle period at idle.
- Immediately after the workload.
- After 5 and 10 minutes of background idle.
- During and after a restore.
- During induced pressure.
- After the active tab is used again.

Report per-process values and the aggregate method. Never publish a single "NOVA uses X MB" number without its definition.

### 4.5 System pressure

- Available physical memory.
- Commit charge and available commit.
- Pagefile activity.
- CPU load.
- Disk queue/latency.
- Input latency.
- Number of browser processes.
- Renderer crashes and OOM events.

Use a controlled pressure tool in a test VM or a dedicated machine. Do not destabilize a production workstation.

### 4.6 Restore

For 10, 25, and 50 tabs:

- Launch to selected tab interactive.
- Launch to all visible tabs interactive.
- Launch to full session loaded.
- Peak memory during restore.
- Input latency during restore.
- Number of network requests during restore.
- Restore failures.
- State preservation: scroll, form data, history, media position where applicable.

### 4.7 Input latency and responsiveness

- Input event to visible response.
- Long tasks on the UI thread.
- Dropped frames during tab switch and scroll.
- Shell response while a page is CPU-bound.
- Menu open time.
- Address-bar keystroke latency.

Use ETW, PresentMon, or in-app tracing. Browser DevTools performance profiles are useful for page-level diagnosis but are not a cross-browser total-memory or total-startup metric.

### 4.8 Energy

- Power at the wall (preferred) or battery discharge rate.
- ETW energy estimates as a secondary signal.
- Fixed brightness, refresh rate, network, and power plan.
- Idle browsing, video playback, and mixed workload.
- Same content, resolution, and player settings.

Report the measurement device and its accuracy. Do not infer battery life from CPU utilization alone.

### 4.9 Stability

- Renderer crashes per session-hour.
- Browser crashes per session-hour.
- OOM events per session-hour.
- Restore success rate.
- Data-loss incidents.
- Hung-process events.
- Update/rollback failures.

A memory policy that improves memory but increases crashes or data loss fails the benchmark.

## 5. Workloads

| ID | Workload | Purpose |
|---|---|---|
| W1 | Cold start to address bar | Startup baseline. |
| W2 | Warm start to address bar | Warm startup. |
| W3 | New tab readiness | Shell responsiveness. |
| W4 | 5 ordinary tabs | Light browsing. |
| W5 | 10 ordinary tabs | Common workload. |
| W6 | 20 ordinary tabs | Heavy browsing. |
| W7 | 50 tabs | Stress and restore. |
| W8 | Mixed: video, web mail, documents, news, social | Realistic mix. |
| W9 | Background idle for 10 minutes | Background work and suspension. |
| W10 | Restore 10/25/50 tabs | Progressive restore. |
| W11 | Induced memory pressure | Feather Engine behavior. |
| W12 | Extensions on/off | Extension cost. |
| W13 | Protection off/standard/aggressive | Compatibility and resource effect. |
| W14 | Video playback on battery | Energy. |
| W15 | Rapid tab switching | Input responsiveness. |
| W16 | Renderer crash and recovery | Stability and session integrity. |

### 5.1 Site-list requirements

- Version and archive the exact URL list.
- Cover the categories in COMP-002.
- Record consent banners, login state, and personalization.
- Use test accounts where login is required; never use personal credentials.
- Disable sync and personalized recommendations.
- Record ads, autoplay, and video state.
- Keep the same site list for every browser in a comparison.

## 6. Experiment protocol

1. **Prepare the machine:** apply the same Windows updates, power plan, display settings, and background-app state for every run.
2. **Prepare the browser:** fresh profile unless the workload requires a realistic profile; record extensions, flags, and policies.
3. **Warm up:** run the workload once and discard the result, unless the test is specifically cold-start.
4. **Randomize or counterbalance** browser order to reduce thermal and cache bias.
5. **Repeat:** at least 5 repetitions per condition; 10+ for startup and tab switching.
6. **Record:** raw timestamps, process metrics, versions, and any deviations.
7. **Analyze:** report median, interquartile range, min/max, and sample size. Do not report only the best run.
8. **Attribute:** identify whether a difference comes from the shell, engine, restore, policy, network, or measurement error.
9. **Archive:** keep raw data, scripts, and environment notes with the report.

## 7. Tools

Use documented, versioned tools. Examples:

- **ETW / Windows Performance Recorder and Analyzer** for process, CPU, disk, and input tracing.
- **PresentMon or ETW-based frame timing** for presentation and frame pacing.
- **`Get-Counter` / `typeperf`** for system counters.
- **`Get-Process`, `Get-CimInstance Win32_Process`, `GetProcessMemoryInfo`** for process memory.
- **Power meter** for wall-power energy measurement.
- **Browser tracing/devtools** for page-level diagnosis.
- **Custom harness** for workload orchestration and raw-data capture.

Record tool versions and command lines. Do not treat Task Manager's "Memory" column as a defined cross-browser metric.

## 8. Reporting template

### 8.1 Environment

| Field | Value |
|---|---|
| Date/time | |
| Machine | |
| CPU / RAM / storage / GPU | |
| Windows edition/build | |
| Power plan / battery state | |
| Display / scaling / refresh | |
| Network | |
| Background load | |
| Browser versions | |
| Extensions | |
| Flags/policies | |
| Site-list version | |

### 8.2 Results

| Metric | Chrome | Edge | NOVA | Notes |
|---|---:|---:|---:|---|
| Cold start to address bar (median, IQR) | | | | |
| Selected tab first paint | | | | |
| Loaded tab switch p95 | | | | |
| Suspended tab first content p95 | | | | |
| Working set after 10 tabs | | | | |
| Private working set after 10 tabs | | | | |
| System commit after 10 tabs | | | | |
| Restore 25: selected tab interactive | | | | |
| Restore 25: full session | | | | |
| Peak memory during restore | | | | |
| Input latency during pressure | | | | |
| Crashes/OOM per session-hour | | | | |
| Reloads per session-hour | | | | |

No values are pre-filled. Empty cells mean "not measured," not zero.

### 8.3 Deviations and failures

Record every deviation from the protocol, every failed run, and every crash. Explain whether it was excluded and why. Never silently discard an inconvenient result.

## 9. Statistical reporting

- Report sample size.
- Report median and interquartile range; include min/max for transparency.
- Use confidence intervals when the sample is large enough.
- Do not claim a difference smaller than the measurement noise.
- Do not use a single "average" to hide a bimodal distribution.
- For startup, report the distribution, not only the fastest run.
- For memory, report the sampling point and settle time.
- For energy, report the device accuracy and run duration.

## 10. Anti-patterns

Do **not**:

- Compare Task Manager "Memory" across browsers without defining the metric.
- Sum per-process working sets and call the result unique memory.
- Use one run per browser.
- Compare a fresh Chrome profile to a NOVA profile restored with 50 tabs.
- Compare different site lists, extensions, or account states.
- Measure memory after closing tabs but before the engine settles.
- Count a discarded tab as a memory win while ignoring its reload cost.
- Use vendor "up to" savings as a measured result.
- Disable sandboxing or Site Isolation to improve a score.
- Benchmark on a machine that cannot reproduce the build.
- Publish a chart without raw data and methodology.
- Hide crashes, OOM events, or restore failures.
- Call a result "statistically significant" without a test and a sample size.

## 11. Current status

- No NOVA benchmark results exist.
- No CEF build has been run.
- The audit machine cannot build Chromium and does not have Rust installed.
- The first baseline will be produced in the Phase 1 engine spike on a supported machine.
- Until then, all performance figures in project documents are targets, hypotheses, or vendor claims, clearly labeled.

## 12. Phase 1 measurements required

The engine spike must produce at least:

1. Cold and warm start to address bar.
2. Selected tab first contentful paint.
3. Loaded and suspended tab-switch latency.
4. Memory after 10 and 20 tabs, with working set/private/commit separated.
5. Restore 10/25/50 tabs: selected tab, visible tabs, full session, peak memory.
6. Input latency while a page is CPU-bound.
7. Sandbox and Site Isolation verification.
8. Renderer crash recovery result.
9. Video playback and codec/DRM result.
10. Extension target test result.
11. CEF version and security-release lag.
12. A comparison with stable Chrome and Edge on the same machine and workload.

The output is `ENGINE-SPIKE.md` plus raw data. It is input to ADR-0002, not a marketing report.

## 13. Publication policy

- Publish methodology before or with results.
- Publish raw data where legally and technically possible.
- Label vendor claims and estimates.
- Correct errors publicly and keep a revision history.
- Do not use a benchmark as a substitute for user experience research.
- Do not claim a win on a metric that was not measured.
- Do not claim a causal explanation without an experiment that isolates it.

## 14. Open benchmark questions

1. Which physical machines will serve as the 4/8/16 GB reference set?
2. Which input-latency tool will be the primary source of truth?
3. Will energy be measured at the wall or via ETW, and on which laptop?
4. How will DRM-protected video be tested without violating terms of service?
5. How will per-tab memory be measured if the engine does not expose it?
6. What is the acceptable measurement noise for startup and tab switching?
7. How will the harness handle consent banners and personalized pages?
8. What is the policy for excluding a failed run?
9. Who reviews benchmark reports before publication?
10. How often will the baseline be refreshed?
