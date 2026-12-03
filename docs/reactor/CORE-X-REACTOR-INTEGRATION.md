# CORE-X REACTOR — INTEGRATION / HANDOFF

Fecha: 03/12/2026 · Rama `mission-066/core-x-reactor` · Para: siguiente agente que retome
CPU en NORT, misiones de medios/vídeo y cualquier A/B de rendimiento.

## 1. Qué puede consumir otra misión sin permiso

- **`tools/reactor/`** (harness propio, sin dependencias de Phantom):
  - `capture-threads.ps1` — captura de CPU por proceso/hilo + verificación de reproducción
    (PNG *before*/*after* con SHA-256 → `frames_differ`).
  - `capture-chrome.ps1` / `watch-chrome.csv` — contraparte Chrome del A/B.
  - `analyze_watch.py` — media/p50/p95/máx por árbol y por rol desde el CSV.
  - `analyze_trace.py` — agrega `trace.json` de Chromium a `traceprobe-agg.json`.
  - `thread_sampler.py` — muestreo de CPU por hilo en una ventana.
  - `cdp_codec_probe.py` + `yt-codec-ext/` + `probe_server.py` — qué códec elige YouTube.
- **`docs/reactor/evidence/`** — CSVs, `conditions-*.json` (contaminación por corrida),
  PNG de verificación, `traceprobe-agg.json`. Fuente de cualquier cifra publicada.
- **`docs/reactor/CORE-X-REACTOR-BENCHMARKS.md` §5** — protocolo de repetición.

## 2. Contratos que NO se deben romper

- **Propiedad ajena intacta**: `storage_ffi.rs` (Verde), `trace_probe.*` y
  `benchmark_tree.py` (Phantom), cierre/async de `cef_host.cpp` (Codex/Fortress).
  El harness de reactor está deliberadamente **separado** de la sonda de Phantom: no
  unificar sin acordar con Phantom.
- **Trace = herramienta de diagnóstico, no baseline**: toda corrida con `NORT_TEST_TRACE=1`
  está sesgada al alza. No citar sus números como uso de CPU normal.
- **Corrida válida** = `frames_differ=true` + `foreign_builds=''` + trace OFF.
  Sin las tres, la cifra no entra en ninguna tabla.
- No tocar `main` ni el acceso directo principal; nada de servicios de pago.

## 3. Interfaces abiertas (sin resolver, por si alguien las toma)

1. **H.264 en NORT**: `libcef.dll` trae marcas ffmpeg/H.264 pero la distribución no
   anuncia `avc1` (KNOWN-ISSUES M014). Decisión de empaquetado → fundador.
2. **Audio del renderer**: 3 hilos `AudioOutputDevice` con ~10 ms de bloqueo/iteración
   (wall). Verificar CPU real antes de tocar nada.
3. **VP9 con `power=true`** existe en la GPU pero YouTube elige AV1 (ambos clientes lo
   anuncian). Cambiar el anuncio de códec altera calidad/CPU → decisión de producto.
4. **A/B post-fix**: no existe. Cuando se aplique el primer fix, repetir el protocolo de
   BENCHMARKS §5 con la máquina libre y publicar antes/después con las tres condiciones.

## 4. Relación con las misiones visuales (M0087 LIQUID DESIGN ENGINE y línea monochrome)

- M0066 **no** entregó nada visual: su harness de captura es reutilizable como
  **Quality Lab** (capturas reproducibles + DPI + verificación de frames) por M0087.
- M0087 no debe duplicar medición de CPU: reusar `tools/reactor/` en lugar de crear un
  segundo watchdog.

## 5. Estado del árbol

- Commits en `mission-066/core-x-reactor`: `57dc49c`, `6a01e4a`, `460e56f`, `00755a2`,
  `97f162c`, `554fc97` + cierre de docs de esta entrega.
- Sin cambios fuera de `docs/reactor/`, `tools/reactor/` y `spikes/cef-shell/tests` de
  esta rama.
