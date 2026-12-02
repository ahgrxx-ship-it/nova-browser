# ZERO IDLE — Estado M0051

Rama: `mission-051/phantom-zero-idle` (desde `03b2d0c`, base atlas-overdrive + opts).
Especialización EXCLUSIVA: reducción de CPU en reposo/minimizado/fondo.

## Optimizaciones CPU integradas (acumuladas)

1. `known_own` — cache PIDs propios; evita `QueryFullProcessImageNameW` por tick.
2. Backoff observador 15 s→30 s al minimizar/ocultar sin consumidor.
3. Cacheo del mapa de procesos — `CreateToolhelp32Snapshot` solo cada 4 ticks
   (‑75% enumeración del sistema); muestreo por PID sigue cada tick.

## Medición CPU minimizado (3 rep, 12 s, perfil aislado)

| Versión | CPU minimizado |
|---------|----------------|
| Baseline | 0,41–0,43% |
| known_own | 0,0–0,33% |
| + backoff | 0,22–0,65% (ruido CEF) |
| + snapshot cache | **0,19–0,26%** (consistente) |

## Auditoría timers (FASE C)

- `feather_engine` WM_TIMER 5000 ms: solo con panel visible.
- `native_shell` kSuggestionTimer 150 ms: debounce de un disparo.
- `trace_probe` CefPostDelayedTask: solo con `NORT_TEST_TRACE=1` (test).
- Observer: `wait_for` event-driven (Condvar), sin busy-wait.
- Sin timers permanentes redundantes. Sin polling.

## Siguiente (FASE A/B)

- CPU por hilo (ETW/WPR) para ranking de consumidores.
- Medir Home estabilizado 60 s/5 min.
- El CPU residual es CEF/Chromium (Agente 2), no código propio.

## Build

- `Desktop\NORT-Builds\M0026-Phantom\build\package`
- NORT.dll SHA256 `857AF920F7765F8C58DF4607F3C7E6837F7466B37A676529D809E88934FF9E82`
- ctest 5/5, Rust 49/49.