# FORTRESS UNIVERSAL — Registro de experimentos (Fase 7)

Política: una hipótesis por experimento, A/B con el mismo harness (árbol completo + playback
real), se descarta todo lo que no mejore o empeore.

## Exp 1 — GPU rasterization / zero-copy (compositing)

- Hipótesis: `--ignore-gpu-blocklist --enable-gpu-rasterization --enable-zero-copy` reducen CPU
  de compositing durante reproducción.
- Cambio: env-gated `NORT_TEST_GPU_RASTER=1` (default OFF), build titan-candidate.
- Carga: VP9 1080p, 30 s, 6 núcleos.
- CPU antes: media **1.61%** / p95 3.62%.
- CPU después: media **1.67%** / p95 3.62%.
- Resultado: **sin mejora** (dentro de ruido). Descartado y revertido. El compositing ya es
  eficiente; el coste no está ahí.

## Conclusión de la fase

- VP9 1080p (HW) ya es ~1.5–1.7% sostenido: no hay margen relevante en compositing/raster.
- El coste evitable grande es **AV1 por software** (7.91% vs 1.74% VP9). GTX1650 (Turing) no
  decodifica AV1 por HW; no se puede forzar sin falsear capacidades (prohibido).
- H.264/AAC no están en el build CEF minimal; habilitarlos requiere otra distribución/compilación
  (licencias/redistribución) — a evaluar por integración, sin descargas gigantescas.
- Siguiente cuello a medir: rutas activas (navegación/scroll/ChatGPT) con el mismo harness, y
  CPU idle del browser process (~13% de un núcleo) con stacks (ETW/WPA) en sesión interactiva.