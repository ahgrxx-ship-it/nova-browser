# PHANTOM SINGULARITY — Estado M0048

Rama: `mission-048/phantom-singularity`
Base: `mission-042/atlas-overdrive` (`02e1836`) — Atlas + Horizon + optimizaciones Feather (known_own + backoff).
Directorio: `Desktop\NORT-Phantom`
Build: `Desktop\NORT-Builds\M0026-Phantom\build\package`

## Selección de base

- `mission-047/phantom-absolute-zero` (`a10f02c`) combina Atlas+Fortress+Nexus pero
  divergió antes de atlas-overdrive: NO tiene `find_bar.cpp` (Horizon) ni mis
  optimizaciones `known_own`/backoff. Descartado como base principal.
- `mission-042/atlas-overdrive` (`02e1836`) es la base más completa y compilable:
  Atlas+Horizon + mis optimizaciones. Seleccionada.
- Fortress (SQLite WAL/FULL/FK) y Nexus (recovery/privacy) quedan disponibles para
  cherry-pick selectivo coordinado.

## Verificación (build reutilizado, misma fuente)

- ctest: 5/5 · Rust: 49/49 · arranque OK.
- NORT.exe SHA256 `28F2B317CBBF64CCF4F6C4642C8FD0FA89EDE844910AAD46971738FB21F12D31`
- NORT.dll SHA256 `193CC11EA58F3CDE25DDF633C780F6518D5EA38F29B81ED215CE78218AB01E76`

## Optimizaciones ya integradas (Phantom)

1. `known_own` — cache PIDs propios; evita `QueryFullProcessImageNameW` por tick.
   CPU minimizado 0,41–0,43% → 0,0–0,33%.
2. Backoff observador 15 s→30 s al minimizar/ocultar sin consumidor.

## Siguiente bloque (BLOQUE A — Baseline Lab)

- Arnés reproducible en `tests/` (idle/startup/minimized ya existen).
- Añadir CPU por hilo, handles, despertares/s, p50/p95/p99.
- Registrar hardware/OS/flags en PHANTOM-SINGULARITY-BENCHMARKS.md.

## Pendiente

- ETW/WPR pico ChatGPT (sesión interactiva).
- Cherry-pick selectivo Fortress/Nexus.
- Benchmarks Chrome/Edge (3 rep).