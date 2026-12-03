# FINAL STRIKE — Benchmarks M0072

## NORT 5 páginas, 3 reps (load-all, idle 10, perfil aislado, 6 lógicos)

| Rep | loaded | renderers | startup 1core | idle máquina | WS | first |
|----:|:------:|:---------:|:-------------:|:------------:|---:|------:|
| 0 | 5/5 | 6 | 0,00% | 0,572% | 569 MB | 907 ms |
| 1 | 5/5 | 6 | 0,00% | 1,119% | 573 MB | 1117 ms |
| 2 | 5/5 | 6 | 7,75% | 0,286% | 570 MB | 1253 ms |

- Idle mediana **0,572%** · rango 0,29–1,12% (rep1 outlier).
- WS ~570 MB (vs 753 MB rep0 previo: mejora).
- Startup variable (0–7,75%, rep2 outlier first-run).

## Comparativa previa

| Build | idle mediana | WS |
|-------|-------------:|---:|
| M0064 baseline | 0,57% | 570–753 MB |
| FINAL STRIKE | 0,57% | ~570 MB |

Sin regresión; memoria más estable.

## No medido aquí

- Uso activo sostenido (YouTube/multimedia): OpenCode 4K60 media 5,69%, P95 22,38%, max 30,2%. WPR por función pendiente (admin).
- No se inventan resultados; outliers conservados.