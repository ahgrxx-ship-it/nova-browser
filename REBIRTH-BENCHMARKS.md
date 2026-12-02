# Measurement status

No REBIRTH whole-browser performance results yet. M051 Revision2 comparison used
three runs and five fully loaded synthetic pages: private commit median
354.3 -> 359.1 MiB, idle CPU 0.052 -> 0.104%, first usable page 884 -> 860 ms.
These are historical baselines, not measurements of the new central candidate.
Do not add isolated agent percentages or compare deferred tabs to loaded pages.
Run the existing whole-tree harness sequentially with isolated profiles after
all compilation/packaging is idle. Preserve unsuccessful and noisy outcomes.
