# Measurement status

## Central candidate versus M051 Revision3

Three sequential repeats per version, five loaded synthetic pages, fresh isolated
profiles, same harness, ten-second settled CPU interval. All requested pages
loaded and endpoint process cohorts were stable in every run.

| Median | Revision3 | REBIRTH |
|---|---:|---:|
| Private commit | 366.82 MiB | 369.06 MiB |
| Settled machine CPU | 0.495% | 0.651% |
| First usable fixture | 924.47 ms | 933.56 ms |

No global CPU/RAM/startup improvement demonstrated. The desired idle target was
not reached. CPU samples remain short and variable; do not infer a root cause
from this table alone. No GPU/multimedia/Chrome result is claimed. Raw results
are local in reports/benchmark-before and reports/benchmark-after. The idle
MSBuild reusable node was present; no compiler jobs were deliberately launched
during the comparison. More controlled longer profiling remains required.

No REBIRTH whole-browser performance results yet. M051 Revision2 comparison used
three runs and five fully loaded synthetic pages: private commit median
354.3 -> 359.1 MiB, idle CPU 0.052 -> 0.104%, first usable page 884 -> 860 ms.
These are historical baselines, not measurements of the new central candidate.
Do not add isolated agent percentages or compare deferred tabs to loaded pages.
Run the existing whole-tree harness sequentially with isolated profiles after
all compilation/packaging is idle. Preserve unsuccessful and noisy outcomes.
