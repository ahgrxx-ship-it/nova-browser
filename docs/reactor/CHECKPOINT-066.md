# M0066 CORE-X REACTOR — Checkpoint incremental

Fecha: 03/12/2026 · Rama `mission-066/core-x-reactor` · Base integración `d93c791`.

## Hallazgos verificados (evidencia en `docs/reactor/evidence/`)

1. **Baseline YouTube 4K60 (watch URL, reproducción confirmada por frames cambiantes)**:
   árbol NORT media 5,62 % · p50 1,56 % · **p95 23,43 % · máx 32,29 %** (6 lógicas).
   Desglose por rol: renderer media 3,73 % / p95 17,7 % / máx 28,38 %; gpu 1,27 %; browser 0,38 %.
   Coincide con el 30,1 % reportado por el fundador → son los **picos**, no la media.
2. **Chrome equivalente (mismo vídeo, perfil limpio)**: media 5,33 % · p95 12,24 % · máx 22,91 %.
   NORT = misma media pero **picos ~1,8× mayores** que Chrome.
3. **Trace Chromium (20 s, trace.json 30 MB, reproducción confirmada por título)**:
   Renderer acumula 125 % de wall en hilos completos; dominante = `AudioOutputDevice ·
   ScopedBlockingCall` (3 hilos × ~9,95 ms de bloqueo por iteración, ~98 % del tiempo del
   renderer en esos 3 hilos) + GPU `GpuVSyncThread`. Mapa de costes → `traceprobe-agg.json`.
4. **Sonda de códecs (`codec-probe-result.txt`, servida por `probe_server.py`)**:
   - **H.264/AVC: `supported=false`, `MSE avc1=false`, `canPlayType` vacío** → NORT no
     recibe H.264; YouTube le sirve VP9/AV1.
   - AV1 4K60: `supported=true smooth=true **power=false**` → **decode por software**.
   - VP9: soportado y `power=true` en1080p; AAC (`mp4a.40.2`) **no soportado**, opus sí.
   - `libcef.dll` sí contiene marcas ffmpeg/H264/vp9/av1 → el empaquetado de códecs está,
     pero la distribución probada no anuncia H.264 (KNOWN-ISSUES M014 lo reconoce).
   - **Hipótesis principal de picos**: decode AV1/VP9 4K por software en el renderer
     (coincide con el rol dominante y con que Chrome —con H.264 HW— tenga picos menores).
5. **Contaminación**: todas las corridas previas tuvieron MSBuild u otros agentes activos
   (ver `conditions-*.json`: cpu_load 12–90 %). La única limpia es `yt-4k-verified`
   (`foreign_builds=''`). Repetir A/B liberado el turno de Fortress.

## Reparto de propiedad respetado

- No se edita `storage_ffi.rs` (Verde), `trace_probe.*` ni `benchmark_tree.py` (Phantom).
- Analizadores propios: `analyze_trace.py`, `analyze_watch.py`, `thread_sampler.py`
  (compartidos, no invaden la sonda de Phantom).
- Sin compilaciones ni benchmarks pesados hasta que Fortress libere el turno.

## Siguiente

1. Mediciones A/B liberado el turno: baseline vs fix de picos, condiciones equivalentes.
2. Decisión de fix candidata: empaquetado/habilitación de H.264+HW decode, o reducción del
   costo de audio bloqueante del renderer (ScopedBlockingCall ~10 ms) si el códec no es
   viable por licencia/empaquetado.
3. Entrega Bloque 25: `CORE-X-REACTOR-{STATUS,BENCHMARKS,INTEGRATION,HOTPATHS}.md`.
