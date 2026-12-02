# Cleanup gate

## Verified retirement

| Target | Reason/recovery | Result |
|---|---|---|
| `<Documents>/Codex/2026-11-17/hol/work/unity-final-build` | 917,531,529 logical bytes; every package file hash matched retained M051 Revision3; central Release/runtime/distribution verified; no processes or reparse points | removed |
| `<Desktop>/NORT-Unity-Final` | clean registered worktree at f3b23e0, ancestor of central source; verified Git bundle; no running consumers | retired with git worktree remove |
| `<Desktop>/NORT/reports/distribution-qa/distribution` | 418,073,079 bytes, generated fixture installers/ZIP; source recipes, official release and QA result retained | removed |
| `<Desktop>/NORT/reports/distribution-qa/previous` | 172,063,312 bytes, generated isolated previous installer; retained Revision3 and fixture recipe | removed |
| `<Desktop>/NORT/reports/distribution-qa/run` | 477,463,692 bytes, exclusively synthetic test install/portable/profiles created by this run; QA passed, no processes or links | removed |

Disk free immediately around build retirement: 14,446,804,992 -> 15,349,108,736
bytes (902,303,744 more free, approximately 0.84 GiB). This is a local filesystem
observation, not a claim that the entire mission's net storage has fallen; new
central candidates, recovery bundles and QA artifacts also consume disk.
No Recycle Bin purge. Revision3 application, original agents' dirty/stashed trees,
shared dependency cache and existing unrelated nort files remain explicit
exceptions. Broad Phase Q cleanup is still pending per-component recovery and
agent migration checks. Initial sizes are in REBIRTH-INVENTORY.md.

Combined logical bytes retired from the old build and generated distribution
fixtures: 1,985,131,612 (about 1.85 GiB), plus the small clean worktree. Free disk
after fixture cleanup: 16,416,931,840 bytes. Full-project net savings are not
claimed because central build/recovery data was created during this mission.

Do not delete an agent checkout while its ownership/use is uncertain. Future
cleanup must record exact path, byte size, recovery evidence and result here;
use git worktree remove for registered worktrees. Never empty the Recycle Bin.
