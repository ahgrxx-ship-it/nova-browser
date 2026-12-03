# CPU-TRACE-01 — Atribución por hilos/actividad (M0064)

Rama: `mission-064/phantom-nemesis`. Build: `oblivion-candidate`.
Propiedad: `trace_probe.cpp/h` + análisis de capturas sintéticas.

## Cambio en propiedad (trace_probe.cpp)

- `NORT_TEST_TRACE_CATEGORIES`: override de categorías (permite separar
  scheduler/compositor de `disabled-by-default-cpu_profiler`).
- `NORT_TEST_TRACE_SECONDS`: duración (1..120 s, default 20).
- Permite protocolo: captura limpia (sin profiler) vs stack-sampling, y medir
  perturbación. No crea otro profiler; usa el tracing CEF existente.

## Protocolo reproducible

Entorno (siempre `NORT_TEST_STORAGE_ROOT` NUEVO; nunca solo `--user-data-dir`):
```
NORT_TEST_STORAGE_ROOT=<nuevo abs>
NORT_TEST_TEMPORARY_CEF=1
# Escenario A (baseline): sin NORT_TEST_TRACE
# Escenario B (sched/compositor): NORT_TEST_TRACE=1
#   NORT_TEST_TRACE_CATEGORIES=toplevel,base,cc,gpu,viz,renderer.scheduler
#   NORT_TEST_TRACE_SECONDS=20  NORT_TEST_TRACE_DELAY_SECONDS=5
# Escenario C (stack-sampling): NORT_TEST_TRACE=1 (categorías default con cpu_profiler)
```
Medición: árbol de procesos NORT (descendientes del launcher por ParentProcessId),
suma de CPU (Get-Process .CPU) en ventana de 15 s. 6 lógicos.

## Resultados (3 escenarios, 1 rep, 15 s ventana)

| Escenario | CPU árbol | % 1 core | % máquina |
|-----------|----------:|---------:|----------:|
| A baseline (sin trace) | 4,172 s | 27,8% | 4,64% |
| B sched/compositor (sin profiler) | 1,891 s | 12,6% | 2,10% |
| C stack-sampling (con profiler) | 3,078 s | 20,5% | 3,42% |

- Perturbación aparente stack-sampling vs sched: +1,32% máquina, **dentro del
  ruido** (varianza entre escenarios ±2%; baseline > sched por trabajo de
  arranque). No se afirma ahorro/perturbación como señal robusta con 1 rep.
- Trazas: B=8,2 MB, C=13,4 MB.

## Análisis de captura sintética (trace scheduler, 20 s)

Procesos: TracingService, GPU Process, StorageService, NetworkService, 2 Renderers.
Browser process = **pid 18060** (MessagePumpForUI / HWNDMessageHandler).
Hilo dominante: **tid 8860** (main) — `ThreadController active` 2,10 s/20 s.
Trabajo real main: `MessagePumpForUI DispatchMessage` 0,347 s + `RunTask` 0,081 s
= ~2,2% un core. GPU process: 0,168 s/20 s. `ScopedBlockingCall` 0,049 s.

## Bloque registrado (no eludo UAC)

- WPR/ETW kernel requiere elevación (sesión no admin). No se elude UAC.
- Alternativa CEF usada: `trace_probe` da hilos/actividad pero **no callstacks**
  (eventos `StackSamplingProfiler::StackSamplingProfiler` sin `args.callstack`).
- Atribución por función requiere WPR/WPA con admin (bloqueado) o perfetto.

## Conclusión (reproducible, desfavorable)

- El browser process es event-driven; trabajo real del main ~2,2% un core.
- No hay causa evitable única medida en nuestro código para implementar.
- Función/stack requiere admin (WPR) — registrado como bloqueo.
- No se concluye que reducir CPU de Chromium exija bajar calidad: falta
  perfilado por función con permiso.