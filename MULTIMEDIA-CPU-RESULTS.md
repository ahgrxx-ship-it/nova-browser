# Multimedia CPU — Resultados (Agente 2 · M0065)

Build `nort/build/titan-candidate` (CEF 156). Harness `tools/cpu-oblivion/autoplay_probe.py`
(navega al fixture con URL en argv, auto-reporta playback, cierre graceful) + medidor canónico
`spikes/cef-shell/tests/cpu_tree_probe.py` (árbol completo, media/p95/p99).

## Decode real confirmado (no asumido)

Mismo clip Big Buck Bunny 1080p, 10 s, loop, muted autoplay, perfil aislado.
`currentTime` avanza ~9 s, 700–800 frames decodificados, 1920×1080, `errors: []`, `playing: true`.

## Comparación en condiciones equivalentes (mismo contenido/resolución/máquina, 6 núcleos)

| Códec | CPU árbol media | p95 | Decode |
|---|---:|---:|---|
| VP9 (WebM) | **1.74%** | 3.10% | HW (Turing) |
| AV1 (WebM) | **7.91%** | 10.32% | software (GTX1650 sin AV1 HW) |

→ AV1 cuesta ~4.5x más CPU que VP9. YouTube sirve AV1/VP9; si sirve AV1, NORT decodifica por
software (CPU alta). Dirección real y medible del consumo, no hipótesis GPU.

## Matriz de códecs del build (canPlayType)

H.264 `""` (no) · AAC `""` (no) · VP9 `probably` · AV1 `probably`.
El CEF minimal no trae códecs propietarios (H.264/AAC); H.264 HW no existe en este build.

## Implicación

Para bajar CPU en YouTube: preferir VP9 (HW) sobre AV1, o habilitar códecs propietarios
(H.264 HW) a nivel build/CEF (Codex/distribución). Cualquier cambio se valida con este harness
mismo clip/condiciones, midiendo árbol completo y confirmando frames/currentTime.

## Reglas

Sin asumir hardware; decode confirmado por frames/currentTime; sin bajar calidad/FPS; evidencia
local en reports/ (ignorado). Turno de build liberado para Phantom.