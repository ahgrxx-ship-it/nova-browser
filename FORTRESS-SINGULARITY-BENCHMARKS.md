# FORTRESS SINGULARITY — Benchmarks (solo real)

## SQLite (medido)
- WAL+FULL 345 ms vs default 1.348 s (200 commits) → 3.9x.
- quick_check ~0.1 ms (0.03%).
- Índice `idx_visits_url`: EXPLAIN QUERY PLAN usa índice, sin SCAN (test).
- Compactación: reduce freelist y tamaño tras borrado masivo (test).

## Pendiente (sin datos)
- CPU reposo/navegación (ETW/WPR).
- Memoria privada/working set/GPU.
- Arranque frío/caliente, p50/p95/p99.
- Coste de extensiones.

Método: perfil sintético, misma carga, sin builds simultáneos; no recortar working set.