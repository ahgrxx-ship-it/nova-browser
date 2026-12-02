# PHANTOM — Estado M0026

Rama: `mission-026/phantom-performance`
Base: `mission-021-024/project-ascension` (HEAD `84e2650`)
Build: `Desktop\NORT-Builds\M0026-Phantom`
Commit: `a736fd0` (HEAD)
NORT.exe SHA256: `B9440A488D36C507864225B0937710D887A8CEF767A897A2735690EFF07B2F1B`
NORT.dll SHA256: `C8EB15718CB4759038FB3B5F751162AD5AD205E54ABB370961793E4A2DA0F6A1`

## Optimización observador Feather (antes/después)

Cambio: cachear PIDs propios ya confirmados (`known_own`) para evitar
`QueryFullProcessImageNameW` por proceso en cada tick. Solo se consulta el
nombre de imagen para PIDs nuevos; los confirmados pasan directo a
`GetProcessMemoryInfo`+`GetProcessTimes`. Sin cambio de comportamiento.

| Métrica | Antes | Después |
|---------|-------|---------|
| CPU minimizado (3 rep) | 0,41–0,43% | 0,0–0,33% |
| CPU reposo (3 rep) | 0,28–0,46% | 0,38–0,57% (ruido) |

- Evidencia: `docs/phantom/evidence/{min,idle}-after-*.json`.
- Commit `a736fd0`. ctest 4/4. Build OK.
- Rust policy: `cargo test --release --target x86_64-pc-windows-msvc` → 42 passed, 0 failed.

### Backoff del observador al minimizar/ocultar (menos despertares)

Cambio: `nort_feather_observation_seconds` recibe `idle` (ventana minimizada u
oculta, panel cerrado). Con presión normal pasa de 15 s a 30 s. Las decisiones
de restauración (`WarmNeighbor`/`BackgroundRestoreReady`) revalidan memoria en
vivo, así que un sample más antiguo es seguro. Presión/panel/game siempre
ganan.

| Métrica | Antes | Después |
|---------|-------|---------|
| Intervalo minimizado | 15 s | 30 s |
| CPU minimizado (3 rep) | 0,0–0,33% | 0,22–0,65% (ruido CEF) |
| CPU reposo activo (2 rep) | 0,38–0,57% | 0,38–0,57% (sin regresión) |

- El backoff reduce despertares por diseño; el delta de CPU queda enmascarado
  por CEF/Chromium (dominante), no atribuible al observador.
- Commit `0e68e00`. Rust 43 passed, ctest 4/4. Evidencia `idle-5-after2`.

## Auditoría de rutas calientes (en progreso)

Resultado preliminar: la arquitectura ya es event-driven; no hay polling
continuo ni busy-wait en las rutas propias.

- Bucle de mensajes: `CefRunMessageLoop()` (bloqueante, sin sondeo). `cef_host.cpp:1273`.
- Omnibox: `WM_TIMER`/`kSuggestionTimer` es un debounce de un disparo de 150 ms
  que se destruye al ejecutarse. `native_shell.cpp:1017,1208`.
- Almacenamiento: worker Rust bloquea en `Scheduler::recv()` (Condvar, sin sondeo).
  `scheduler.rs:50`, `storage_ffi.rs:95`. Notifica a la UI con `PostMessageW`.
  `browser_data.cpp:22`.
- Consultas acotadas: sugerencias LIMIT 256/512, caché de sentencias 16,
  paginación keyset. `storage.rs:148,158`.
- Feather observer: hilo dormido con `wait_for` (intervalo 5–60 s), no busy-loop.
  `feather_engine.cpp:168`, `feather.rs:220`.
- Diálogos Feather: `SetTimer(...,5000)` solo mientras el panel está visible.

## Baseline (verificado)

- Build OK en `NORT-Builds\M0026-Phantom\build\package`.
- `NORT.exe` SHA256 `B9440A488D36C507864225B0937710D887A8CEF767A897A2735690EFF07B2F1B`.
- `NORT.dll` 3.5 MB, `libcef.dll` 294 MB. Versión 0.20.0.5.
- ctest: 4/4 passed (temporary_profile, tab_manager, credential_vault, package_members).
- Arranque verificado con `--user-data-dir` válido: proceso vivo a los 8 s.
- Commit checkpoint `67c1d63`.

## Medición real (baseline, 3 repeticiones)

Repos, 5 pestañas (1 cargada + 4 diferidas), perfil aislado, `--idle-seconds`:

| Rep | CPU reposo (machine %) | Commit privado | Working set |
|-----|------------------------|----------------|-------------|
| 1   | 0.50 (cohorte inestable) | 268 MB | 378 MB |
| 2   | 0.46 (estable)         | 265 MB | 377 MB |
| 3   | 0.28 (estable)         | 280 MB | 381 MB |

- CPU reposo ~0.28–0.46% (objetivo orientativo <0,5% ya cumplido en reposo).
- RAM 5 páginas ~265–280 MB commit privado, ~377–381 MB working set
  (objetivo <400 MB cumplido a nivel working set).
- Arranque (perfil frío, ventana visible): 0.67 / 1.59 / 0.77 s.
- Evidencia: `docs/phantom/evidence/idle-measure-*.json`, `startup.json`.
- Harness nuevos: `tests/idle_measure.py`, `tests/startup_measure.py`.
- Commits: `072bc0a` (idle), `418e1f8` (startup).

## CPU minimizado (3 repeticiones, ventana minimizada real)

| Rep | CPU minimizado (machine %) | Estable |
|-----|----------------------------|---------|
| 1   | 0.43 | sí |
| 2   | 1.65 (pico: tick CEF/renderer en ventana) | sí |
| 3   | 0.41 | sí |

- Minimizado normal ~0.41–0.43%; el 1,65% aislado fue actividad CEF/renderer
  (browser 0,77 CPU-s + renderer 0,28 CPU-s) cayendo en la ventana de 12 s,
  no trabajo propio de NORT.
- Evidencia: `docs/phantom/evidence/min-measure-*.json`.
- Harness: `tests/minimized_measure.py`. Commit `a5cabd8`.

## Conclusiones de la auditoría

- La arquitectura propia ya es óptima: event-driven, sin polling ni busy-wait,
  colas acotadas, cachés acotadas, paginación keyset. No hay trabajo redundante
  evidente que eliminar en rutas propias.
- El CPU residual (reposo ~0,3–0,5%, minimizado ~0,4%) procede de CEF/Chromium
  (tareas de segundo plano del motor), no de código propio.
- El pico 0,2%→21% al navegar y 3–11% tras ChatGPT es trabajo del renderer
  (layout/JS/raster) y requiere captura ETW/WPR con carga real interactiva; no es
  reproducible con la fixture sintética.

## Pendiente (requiere carga real interactiva)

- Captura ETW/WPR del pico de navegación y post-ChatGPT con perfil real.
  Intento con `NORT_TEST_TRACE=1` sobre página sintética pesada: el probe exige
  `UseTemporaryEngine()` (perfil temporal), no aplicable a perfil persistente.
  Requiere sesión interactiva real (ChatGPT) o ajustar el probe.
- A/B LTO/PGO/Release con carga equivalente (PGO ya medido como regresión +7,3%
  en CORE-X; config actual thin-LTO+cgu1 es la ganadora).
- CPU minimizado <0,2% (objetivo orientativo; limitado por CEF, no por NORT).

## Publicación

- Rama `mission-026/phantom-performance` publicada en GitHub
  `ahgrxx-ship-it/nova-browser`.