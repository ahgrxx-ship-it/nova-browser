# M0071 · GENESIS · evidence probes

Reproducible scenarios for the components this mission owns: link clicks,
link context menus, tab reordering and the interaction cost of each.

Nothing here talks to the network: every fixture is served from
`tests/fixtures/links.html` through `file://` or a local static server, so a
measurement never depends on a third party's latency.

## Fixtures

| Fixture | Covers |
| --- | --- |
| `tests/fixtures/links.html` | plain link, `target=_blank`, `target=oauth`, `window.open`, `preventDefault` link, `javascript:` link, image inside a link, bare image, long text for selection |

Each anchor carries `data-case` so a probe can report which case a click hit.

## Scenarios

| Probe | What it checks | How |
| --- | --- | --- |
| `tests/link_menu_test` | click → destination mapping, link menu rows, safe destinations | unit test, no browser |
| `tests/tab_manager_test` | `DropAnchor` keeps the pinned block intact while dragging | unit test, no browser |
| `tests/cpu_tree_probe.py` | whole process-tree CPU while a scenario runs | existing probe |
| `tests/genesis_interaction_probe.py` | CPU during scripted link interaction | drives `NORT.exe` with a fixed click sequence and samples the tree |

## Measuring

```
python tests/genesis_interaction_probe.py --exe <path to NORT.exe> --seconds 30 \
    --fixture tests/fixtures/links.html --out reports/genesis/<run>.json
```

The probe records, per sample: total CPU of the process tree, the number of
renderer processes, and the wall time. It reports the median and the 90th
percentile so a single slow sample cannot be presented as the result. It never
publishes a number without the fixture and the command line that produced it.

## Rules

- Never measure while another agent is building.
- Use a fresh synthetic profile (`NORT_TEST_STORAGE_ROOT`), never a personal one.
- Sandbox, Site Isolation and TLS stay on; nothing is throttled or downscaled.
- A measurement without a matching baseline in `GENESIS-BENCHMARKS.md` is a
  note, not a result.
