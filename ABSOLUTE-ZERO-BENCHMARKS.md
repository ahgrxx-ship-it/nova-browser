# ABSOLUTE ZERO — Benchmarks (solo datos reales)

## WAL / synchronous / quick_check (medido)

`policy/examples/integrity_bench.rs`, 200 commits IMMEDIATE, datos sintéticos:

| modo | commit | quick_check | check/commit |
|---|---|---|---|
| default (delete/FULL) | 1.348 s | 346 µs | 0.03% |
| wal-full | 345 ms | 109 µs | 0.03% |
| wal-normal | 8.4 ms | 108 µs | 1.28% |

- WAL+FULL: ~3.9x más rápido que el default, con durabilidad FULL.
- quick_check: ~0.1 ms por apertura (guard de integridad casi gratuito).

## Pendiente (sin datos, no inventar)

- CPU reposo/minimizado/navegación (ETW/WPR por proceso/hilo).
- Memoria privada, working set, GPU.
- Arranque frío/caliente, primera interacción.
- Latencias p50/p95/p99 de pestañas y omnibox.
- Comparativa NORT vs Chrome/Edge con perfil y carga equivalentes.

## Método

- Mismo perfil sintético, misma carga, sin compilaciones simultáneas.
- Separar pestañas cargadas de pendientes.
- No recortar working set artificialmente.