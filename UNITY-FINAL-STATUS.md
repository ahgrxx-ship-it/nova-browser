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
- Release CEF build running; Windows runtime, visual QA, package and benchmark
  results must be recorded before promoting the desktop shortcut.
- Existing desktop shortcut and every previous build/profile retained.

Next: resolve compiler errors, run CTest and isolated persistent smoke, then
Sentinel and equivalent before/after measurements. Connected and authenticated
Google/MV3 require their own runtime evidence. This checkpoint is not a Beta.
