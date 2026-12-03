# PHANTOM NEMESIS — Estado M0064

Rama: `mission-064/phantom-nemesis`.
Directorio: `Desktop\nort\worktrees\oblivion`.
Build: `Desktop\nort\build\oblivion-candidate\package`.

## Revisión Codex (e12d204) — correcciones

1. **BUG Opt 3 revertido**: `++tick` quedaba dentro de `if(tick%4==0||ids.empty())`,
   por lo que tras el primer tick no volvía a enumerar hijos; además 20–120 s
   omitía renderers nuevos y producía métricas aparentemente válidas. **Revertido
   a snapshot por tick** (original REBIRTH). `feather_engine.cpp` queda
   byte-idéntico a `b97bde1` (verificado con `git diff`). Rediscovery inherente
   al enumerar cada tick. No se afirma ahorro global sin A/B.
2. **`profile_tree.py` eliminado**: era una autoridad de medición competidora.
   Se reutilizará `cpu_tree_probe.py` canónico (Codex lo corrige en atlas-nemesis).
   No edito archivos compartidos de Codex.

## FASE A — Profilerado (real, antes de la revisión)

Medición idle home (12 s) por tipo Chromium: browser(shell+CEF) 1,5–2,9% máquina
/ 85–91 hilos, renderer 1,0–1,5%, gpu 0,24–0,48%, utility 0,07–0,41%.
**Demostrado**: el shell solo añade 2 hilos event-driven (feather observer +
storage worker `recv()` bloqueante); 85–91 hilos = CEF/Chromium. `sleep(5ms)` en
`#[test]`, no producción. (Medición con herramienta no canónica; no reutilizar.)

## FASE B/C — Auditoría de rutas críticas (todas event-driven)

- Message loop: `CefRunMessageLoop()` bloqueante (cef_host.cpp:2343).
- Storage worker: `requests.recv()` bloqueante; la UI sondea por `Notify`→
  `PostMessageW(kReplyMessage)`→`Poll()` (browser_data.cpp:22-24,69-73), no timer.
- Scheduler: Condvar, `recv()` espera en `wake.wait` sin trabajo (scheduler.rs:50-82).
- Feather observer: `wake_.wait_for(lock, seconds, pred)` (feather_engine.cpp).
- Home sin animación continua (solo `island-in` 220 ms one-shot).
- NORT acepta URL como `argv[1]` (cef_host.cpp:2329), no `--url`.

## FASE D — Validación

- `feather_engine.cpp` idéntico a `b97bde1` (build ya verificado: ctest 15/15,
  Rust 67/67). Rebuild diferido por turnos (MSBuild/Codex activos al revisar).
- No se inventan resultados ni se afirma ahorro sin A/B.

## Realidad del 30,1% en YouTube

- Falta perfilado real por hilo/función. No concluir que reducir CPU de Chromium
  exige bajar calidad. El shell propio está minimizado y event-driven.

## Pendiente

- Reusar `cpu_tree_probe.py` canónico para A/B con `NORT_TEST_STORAGE_ROOT`.
- Perfilado ETW/WPR por hilo/función (sesión interactiva).
- No se toca diseño, acceso directo, main ni carpetas dispersas.