# Initial inventory — 2026-12-02

Exact local paths, bytes, file counts, branches, dirty files, stashes and
worktrees are in `<Desktop>/NORT/reports/inventory-20261202-1.json`.
This local evidence is not published because it contains machine paths.

| Component | GiB | Disposition |
|---|---:|---|
| NORT-Builds | 22.74 | retain until new candidate and recovery verified |
| Codex NORT work/cache | 25.55 | pinned CEF/Rust/builds; classify per child before cleanup |
| CoreX | 5.02 | dirty status document; preserve |
| Antigravity | 1.39 | preserve pending dependency/build review |
| Fortress | 0.79 | preserve agent checkout |
| original nova-browser | 0.66 | four modified files; preserve |
| OpenCode | 0.44 | preserve historical branch |
| Elegance | 0.41 | reviewed Obsidian proposal, not whole-merge compatible |
| Atlas | 0.15 | dirty and untracked tests; preserve |
| Phantom / Precision | 0.14 / 0.13 | published proposals; active-consumer status pending |
| Sentinel | 0.04 | stash 87fbce5; preserve |

These are logical file sizes; reparse points are excluded. Rows are distinct
top-level roots. New central source/build output was created after this snapshot.
The existing parent nort directory has older files of unverified ownership;
none are deleted or reclassified as browser artifacts.
