# CORE-X REACTOR — HOTPATHS (borrador)

Estado: **provisional** — mapa de costes por traza wall-time + sonda de códecs.
Pendiente de confirmación con CPU por hilo bajo reproducción verificada
(`thread_sampler.py`) en condiciones limpias (turno de Fortress liberado).
Evidencia: `docs/reactor/evidence/` (ver `CHECKPOINT-066.md`).

## 1. Cadenas calientes identificadas

| # | Cadena | Proceso/hilo | Evidencia | Veredicto |
|---|--------|--------------|-----------|-----------|
| H1 | `AudioOutputDevice · ScopedBlockingCall` ~10 ms × 3 hilos | Renderer | `traceprobe-agg.json`: 98 % + 31 % + 18 % de wall del hilo | **Espera, no CPU** (paceo de audio). Descartado como foco de CPU; solo consume wakeups. |
| H2 | Decode AV1 por software (dav1d) en YouTube 4K | Renderer/GPU | `codec-probe-result.txt`: AV1 `power=false`; `nort-yt-codec.txt` + `chrome-yt-codec.txt`: YouTube sirve `av01.*` a NORT **y** a Chrome | **Principal sospechoso de picos p95/máx** (30 %). GTX 1650 sin NVDEC AV1 → software. Afecta a ambos navegadores; el objetivo absoluto <15 % depende de él. |
| H3 | `GpuVSyncThread · ThreadController active` 64 ms medios | GPU | `traceprobe-agg.json` 4,83 % wall | Espera de VSync; normal con reproducción a 60 fps. |
| H4 | `StackSamplingProfiler` activo en ~10 procesos (0,2–1,2 % wall c/u) | todos | `traceprobe-agg.json` (Renderer 4548/16640/2068/2852, GPU, browser, servicios) | **Pendiente**: muestreo de stacks continuo; aún no verificado en Chrome. Acumulado potencial ~4–6 % wall. Confirmar con A/B y decidir si es Chromium por defecto o arrastre propio. |
| H5 | `ThreadPoolSingleThreadCOMSTASharedForegroundBlocking` 548 ms / 3926 tareas | browser | `traceprobe-agg.json` 2,74 % wall | Tareas COM STA del shell nativo (UI win32). Revisar si el shell genera trabajo innecesario durante reproducción. |
| H6 | Observador Feather (`FeatherEngine::Observe`) | browser | `feather_engine.cpp:87-191` + `feather.rs` intervalos 5–30 s | Snapshot de procesos + memoria cada 5–30 s. Coste por pase ~ms → <0,1 % sostenido. **No es el foco**; conservar. |

## 2. Cadenas descartadas con evidencia

- **H.264 ausente como causa de picos**: Chrome también recibe AV1 en el mismo vídeo
  (`chrome-yt-codec.txt`), así que el códec no explica NORT-vs-Chrome; sí explica el
  nivel absoluto de picos (ambos en decode SW AV1 en esta GPU).
  Confusor a vigilar en el A/B: la escalera ABR de NORT llegó a 4K en ~19 s mientras
  Chrome seguía en 720/1080 → igualar resolución de muestreo antes de comparar.
- **Aceleración gráfica desactivada**: NO. Trace meta = ANGLE D3D11 GTX 1650;
  `D3DVideoDecoder::DoDecode` presente en GPU process → ruta HW D3D viva.
- **Inyección de JS/CSS en páginas**: no hay `ExecuteJavaScript`/script injection en
  `cef_host.cpp` (solo `load-extension` en modo Connected).
- **Timers propios durante reproducción**: los `SetTimer` de `feather_engine.cpp` son de
  paneles (5 s, solo visibles); `native_shell.cpp:940` (150 ms) solo con sugerencias.
- **Schedulers/threads Rust** (`scheduler.rs`, `privacy.rs`, `migration.rs`): bloqueados en
  condvars/loops con espera; sin spin.

## 3. Plan de ataque (cuando libere el turno)

1. **Confirmar H2 con CPU por hilo**: `thread_sampler.py --children` sobre NORT con
   reproducción verificada (frames cambiantes). Si dav1d aparece como hilo más
   caliente → H2 confirmado.
2. **Decisión de fix H2** (en orden, sin desactivar funcionalidades):
   a. H.264/empaquetado de códecs (KNOWN-ISSUES M014) → YouTube sirve H.264 con decode
      HW D3D → el mayor salto posible. **Viabilidad (research externo, Bloque 21)**:
      las distribuciones binarias oficiales de CEF NO incluyen codecs propietarios;
      exige rebuild de CEF con `is_official_build=true proprietary_codecs=true
      ffmpeg_branding=Chrome` (godot-cef, cefpython#471, cef#3559). Build completo de
      Chromium en esta máquina compartida (6 lógicas, lease de Fortress) = fuera de
      presupuesto ahora; alternativas: prebuilt de terceros con la versión exacta
      `156.0.32+g3d1f4ab+chromium-156.0.8078.109` (riesgo de cadena de suministro,
      validar SHA-256) o escalado al fundador. **No usar sin aprobación.**
   b. Si (a) no es viable: investigar por qué `D3DVideoDecoder` no se usa para AV1 en
      esta GPU (correcto: sin NVDEC AV1) y si YouTube puede servir VP9 HW preferente
      sin desactivar AV1 (p. ej. capacidad declarada honesta según plataforma).
3. **H4**: A/B de `StackSamplingProfiler` (¿activo también en Chrome?).
4. **H5**: revisar origen de tareas COM STA del shell durante reproducción.
5. Remedir A/B con condiciones equivalentes (ventana 1000×740, mismo warmup, sin builds).

## 4. Objetivos de referencia (M0066)

- Uso habitual sostenido <15 % (media actual 5,62 % ya en rango), **picos p95 ≤15 %**
  (actual 23,4 %), aspirar p95 5–10 % si H2 se resuelve.
- Reposo/minimizado: sin regresión frente a baseline (0,05–0,65 %).
