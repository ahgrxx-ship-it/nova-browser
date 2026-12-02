# ABSOLUTE ZERO — Estado

Objetivo: máximo ahorro de recursos sin sacrificar protección del trabajo.
Estado: checkpoint compilable publicado; mediciones pendientes.

## Realizado (medible)

- WAL+FULL medido: 3.9x más rápido que journal por defecto; quick_check ~0.1 ms
  (0.03% del coste de commits). Ver ABSOLUTE-ZERO-BENCHMARKS.md.
- Recuperación y privacidad en Rust con 53 tests (Fortress/Nexus).

## No afirmado (aún sin medir)

- CPU reposo <0,5% / minimizado <0,1–0,2%: OBJETIVOS, no resultados.
- Memoria privada/working set/GPU: sin medir.
- Arranque <1 s: objetivo, no medido.
- GameSense/Feather por RAM: diseño, sin validación.

## Siguiente medición concreta

1. ETW/WPR: `wpr -start CPU` durante navegación y reposo; por proceso/hilo.
2. Marcar p50/p95/p99 de apertura/cambio de pestaña y omnibox.
3. Registrar memoria privada y working set con el mismo perfil sintético.