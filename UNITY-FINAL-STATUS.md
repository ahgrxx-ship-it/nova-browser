# M051 — integration checkpoint

Base: `mission-050/project-unity`, `bbe81b16fe23b19a14ba203642db474f0769c168`.
Independent checkout and branch: `mission-051/unity-final`. Main unchanged.

## Inventory reviewed on Windows

- Verde: LEVIATHAN/UNITY consumers include Home editor, menu, tab groups,
  workspaces, privacy/backup/maintenance panel and persistent per-site zoom.
- Phantom: PID generation cache and minimized observer backoff already in UNITY.
  Uncommitted work in Phantom's checkout remains untouched.
- Fortress: privacy/recovery/maintenance Rust modules and native consumers already
  in UNITY. Local maintenance changes remain in the agent's checkout.
- Sentinel: P0/P1 and A/B/C harness imported. Corrected Win64 Toolhelp handles
  and image path matching before relying on residual-process assertions.
- Atlas/Horizon: tab model, native find and official zoom present. Restored the
  tested CORE-X thread-local allocation assertions from Atlas, preserving the
  positive leak-detection control instead of disabling tests.
- OpenCode/CORE-X and Liquid/Eclipse: existing source preserved; laboratory
  modules are not claimed as product optimizations without runtime consumers.
- Spectre: no published spectre-zero/engine branch in fetched remote inventory;
  no Shield implementation can safely be invented or marked integrated.

All desktop Git checkouts were inspected read-only. Dirty Atlas, Phantom,
Fortress, CoreX and original nova-browser trees remain intact. No branch merges.

## Corrections in this block

- Loopback redirect fixture accepts speculative connections concurrently.
- Sentinel resolves executable paths with query-only access and full Win64
  snapshot handles; ambiguous matching processes cannot be reported clean.
- Packaging resolves licenses for the actual Windows target, avoiding an
  unrelated offline dependency-resolution failure.

## Evidence and gate

- Windows Rust policy: 58 passed, zero failed.
- Release CEF build passed after fixing UTF-16 zoom integration. CTest 12/12.
- Persistent smoke passed two cross-origin cycles and subsequent package cycles:
  HTTPS, favorites, sessions, tabs, shutdown and cleanup.
- Sentinel P0: 5 passed. P1: 4 passed, zero failed, two informational cases
  (foreground focus and synthetic Ctrl+F are not claimed verified).
- Visual execution exposed a maximize regression: WM_WINDOWPOSCHANGED swallowed
  DefWindowProc and prevented generated WM_SIZE. Fixed normal dispatch while
  preserving Liquid veil updates. Rebuild and visual recheck required.
- Review-integrated Verde 7f43bf9: bounded asynchronous history/bookmarks in
  Command Center, compiled successfully on MSVC.
- Installer/portable generated; unsigned. Installation/update tests remain pending.

## Measured comparison (three runs, five loaded synthetic pages)

Previous desktop Atlas vs Unity, isolated profiles, same harness and pages:
private commit median 354.3 -> 359.1 MiB; settled machine CPU median
0.052 -> 0.104 percent; first usable fixture median 884 -> 860 ms.
All five pages loaded and idle process cohorts stable in all six runs.
Five-second idle samples are noisy; no memory/CPU improvement is demonstrated.
Measurements precede the final WM_WINDOWPOSCHANGED dispatch correction.
Raw results remain outside Git; no personal profiles were inspected.

Next: resolve compiler errors, run CTest and isolated persistent smoke, then
Sentinel and equivalent before/after measurements. Connected and authenticated
Google/MV3 require their own runtime evidence. This checkpoint is not a Beta.
