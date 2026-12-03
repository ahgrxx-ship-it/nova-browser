# CORE-X REACTOR — STATUS

Fecha: 03/12/2026 · Rama `mission-066/core-x-reactor` · Estado final: **CERRADA con diagnóstico,
sin fix de CPU en producción** (directriz del usuario: etapa de optimización CPU terminada).

## 1. Qué entregó la misión

| Artefacto | Ruta | Estado |
|---|---|---|
| Checkpoint incremental | `docs/reactor/CHECKPOINT-066.md` | ✅ |
| Rutas calientes + veredictos H1–H6 + plan de ataque | `docs/reactor/CORE-X-REACTOR-HOTPATHS.md` | ✅ |
| Benchmarks con procedencia y caveats | `docs/reactor/CORE-X-REACTOR-BENCHMARKS.md` | ✅ |
| Integración / handoff | `docs/reactor/CORE-X-REACTOR-INTEGRATION.md` | ✅ |
| Harness de medición reproducible | `tools/reactor/` | ✅ |
| Evidencia cruda (CSV + condiciones + trazas) | `docs/reactor/evidence/` | ✅ |
| **Fix de CPU en código de producción** | — | ❌ **no aplicado** (etapa cerrada antes) |

## 2. Estado honesto de los objetivos

Detalle completo en `CORE-X-REACTOR-BENCHMARKS.md` §4. Resumen:

- **Uso habitual <15 %**: cumplido en la única medida válida con reproducción verificada
  (media 5,62 % / p50 1,56 %), **pero con la sonda de trace activa** (sesgo al alza) y con
  builds ajenos en la ventana.
- **Picos p95 ≤15 %**: **NO cumplido** (p95 23,43 %, máx 32,29 %) y sin fix aplicado.
- **A/B antes/después**: **no existe** — ninguna corrida limpia con reproducción verificada
  llegó a tener par «antes/después». No se publica ningún número de mejora.
- **Comparación con Chrome**: hecha (media 5,33 % / p95 12,24 %) con confusor de resolución
  ABR documentado; NORT = misma media, picos ~1,8× mayores.

**Regla aplicada**: cifras recomputadas desde los CSV de `evidence/`, no reutilizadas de
notas; toda figura lleva procedencia; ningún objetivo se presenta como resultado.

## 3. Diagnóstico que queda publicado (para quien retome)

- El códec **no** explica la diferencia NORT vs Chrome: ambos eligen AV1 por software
  (GTX 1650 sin NVDEC AV1); NORT además no anuncia H.264 (`supported=false`).
- Coste de picos concentrado en 3 hilos `AudioOutputDevice · ScopedBlockingCall`
  (renderer) + `GpuVSyncThread` → mapa en `evidence/traceprobe-agg.json`.
- La sonda `NORT_TEST_TRACE=1` añade CPU: **cualquier corrida con trace ON sirve para
  trazas, no como baseline de CPU**.
- Veredictos por hipótesis (H1–H6) y orden de ataque en `CORE-X-REACTOR-HOTPATHS.md`.

## 4. Cómo retomar (resumen; protocolo completo en BENCHMARKS §5)

1. Confirmar máquina libre: `Get-Process cl,MSBuild,cmake,cargo,rustc,ninja`.
2. `powershell -File tools/reactor/capture-threads.ps1 ... -DurationSec 60 -WarmupSec 40`
   → aceptar la corrida **solo si** `summary.json` trae `frames_differ=true`.
3. Trace OFF para CPU; ON solo para trazas. Analizar con `tools/reactor/analyze_watch.py`.

## 5. Restricciones respetadas

- No se tocó `storage_ffi.rs` (Verde), `trace_probe.*`/`benchmark_tree.py` (Phantom) ni el
  cierre/async de `cef_host.cpp` (Codex/Fortress).
- Sin campañas de benchmark que excedieran lo acordado; máquina compartida: nunca se
  mataron procesos ajenos; sin tocar `main` ni el acceso directo principal.
- Sin servicios de pago; todo el harness usa Python stdlib + PowerShell + CDP local.
