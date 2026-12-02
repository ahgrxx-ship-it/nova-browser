# PHANTOM — Estado M0026

Rama: `mission-026/phantom-performance`
Base: `mission-021-024/project-ascension` (HEAD `84e2650`)
Build: `Desktop\NORT-Builds\M0026-Phantom`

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

## Pendiente

- Compilación baseline y arranque verificado.
- Medición real (CPU reposo/minimizado, RAM 5 páginas, arranque, latencias).
- Investigación ETW/WPR del pico 0,2%→21% al navegar y 3–11% tras ChatGPT.
- A/B LTO/PGO/Release con ≥3 repeticiones.