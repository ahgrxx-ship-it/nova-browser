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
5. **Codec elegido realmente por YouTube (extensión `yt-codec-ext` + CDP `cdp_codec_probe.py`)**:
   - **NORT elige AV1**: `video/mp4; codecs="av01.0.01M.08"` → `av01.0.04M.08`, audio opus;
     ABR sube 640→1080→854→3840x2160 con reproducción verificada (`frames total` avanza).
   - **Chrome 158 (mismo vídeo, misma máquina) también elige AV1**: `av01.0.05M.08` →
     `av01.0.04M.08`. → **El códec NO explica la diferencia de picos NORT vs Chrome**;
     ambos caen a decode AV1 por software (GTX 1650 sin NVDEC AV1).
   - VP9 está disponible con `power=true` (SÍ hay decode HW VP9 en esta GPU) — YouTube no
     lo elige porque ambos clientes anuncian AV1.
6. **Aceleración gráfica intacta en NORT**: trace meta = `ANGLE (NVIDIA GTX 1650) D3D11`,
   sin `--disable-gpu` ni `--disable-features` de media en el command line del trace;
   sin inyección de JS/CSS en páginas ajenas (no hay `ExecuteJavaScript` en carga).
   UI propia nativa (win32 WM_PAINT) + Mica/Acrylic DWM → coste propio solo en invalidaciones,
   no en reproducción estable.
7. **Contaminación**: todas las corridas previas tuvieron MSBuild u otros agentes activos
   (ver `conditions-*.json`: cpu_load 12–90 %). La única limpia es `yt-4k-verified`
   (`foreign_builds=''`). Repetir A/B liberado el turno de Fortress.

## Reparto de propiedad respetado

- No se edita `storage_ffi.rs` (Verde), `trace_probe.*` ni `benchmark_tree.py` (Phantom).
- Analizadores propios: `analyze_trace.py`, `analyze_watch.py`, `thread_sampler.py`
  (compartidos, no invaden la sonda de Phantom).
- Sin compilaciones ni benchmarks pesados hasta que Fortress libere el turno.

## Siguiente

1. Mediciones A/B liberado el turno de Fortress: baseline vs fixes, condiciones
   equivalentes (misma ventana, misma calidad, reproducción verificada, sin MSBuild).
2. Candidatos de fix (por orden de promesa real, sin desactivar funcionalidades):
   a. **Ruta de decode**: confirmar con `thread_sampler` (con reproducción verificada)
      qué hilo/hilo del renderer quema CPU en los picos (¿dav1d AV1 en renderer?);
      si el coste es AV1 SW, valorar con el fundador H.264/empaquetado de códecs
      (KNOWN-ISSUES M014) en vez de desactivar AV1.
   b. **Audio del renderer**: 3 hilos `AudioOutputDevice` con bloqueos de ~10 ms
      (wall, no CPU) — verificar con CPU real si hay margen.
   c. Overhead propio de NORT en la ventana/pestañas durante reproducción.
3. Entrega Bloque 25: `CORE-X-REACTOR-{STATUS,BENCHMARKS,INTEGRATION,HOTPATHS}.md`.
