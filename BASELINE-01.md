# BASELINE-VALIDITY-01 — Baseline controlado NORT/Chrome (M0064)

Rama: `mission-064/phantom-nemesis`. Build: `oblivion-candidate` (rebuild tras merge 83e9c05).
Harness: `benchmark_tree.py` con guard renderer+5páginas (BASELINE-VALIDITY-01).
Perfiles NUEVOS aislados. `--load-all --idle-seconds 10`. 6 lógicos.

## Guard verificado

- Todas las corridas: `loaded=5/5 allLoaded=True renderers=6` (NORT) / Chrome 5/5.
- Rechaza launcher-only (regresión `test_baseline_validity.py` en suite).

## NORT (5 páginas, 3 reps)

| Rep | loaded | renderers | startup 1core | idle máquina | WS | first |
|----:|:------:|:---------:|:-------------:|:------------:|---:|------:|
| 0 | 5/5 | 6 | 4,66% | 0,286% | 753 MB | 1328 ms |
| 1 | 5/5 | 6 | 1,55% | 0,677% | 568 MB | 1134 ms |
| 2 | 5/5 | 6 | 0,00% | 0,573% | 570 MB | 983 ms |

Idle máquina NORT: **0,29–0,68%** (mediana 0,57%). Startup variable (0–4,66%).

## Chrome (5 páginas, 3 reps, --prepare-chrome)

| Rep | loaded | startup 1core | idle máquina | WS | first |
|----:|:------:|:-------------:|:------------:|---:|------:|
| 0 | 5/5 | 3,10% | 0,000% | 728 MB | 909 ms |
| 1 | 5/5 | 13,96% | 4,034% | 732 MB | 860 ms |
| 2 | 5/5 | 0,00% | 0,000% | 684 MB | 1029 ms |

Idle máquina Chrome: 0–4,03% (outlier rep1; mediana 0%). WS ~684–732 MB.

## Lectura

- NORT idle 0,29–0,68% máquina, **competitivo con Chrome** (0–4% con outlier).
- Memoria NORT ~570–753 MB vs Chrome ~684–732 MB: equivalente.
- First fixture NORT 983–1328 ms vs Chrome 860–1029 ms: competitivo.
- Sin regresión CPU evitable medida en el shell (event-driven, ya auditado).
- Resultados desfavorables conservados (outliers Chrome rep1, NORT rep0 startup 4,66%).

## Tests

- ctest 18/18 (incluye session_shape + session_shape_regression).
- No se tocó main, perfiles reales, diseño, acceso directo, cpu_tree_probe.py ni CefHost.