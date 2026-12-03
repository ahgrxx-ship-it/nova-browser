# FORTRESS-UNIVERSAL — Handoff (Agente 2 · M0073)

Rama `mission-073/fortress-universal`. Base integrada `origin/integration/limitless-supremacy`
(2a6c72f) + mis avances. No se tocó `main` ni el acceso directo. Build propio
`nort/build/titan-candidate` (no se mutó nemesis-candidate ni rebirth).

## Commits exactos a incorporar a la compilación central

1. `74e68ca` — CONNECTED-CLOSE-01 causa raíz + fix (Chrome runtime: no `DestroyWindow(container)`,
   ocultar; shell destroy diferido). Valida Connected/Alloy 2 ciclos + permission --connected.
2. `c4240b4` — Multimedia CPU VP9 1.74% vs AV1 7.91% (decode real).
3. (este branch) merge `integration/limitless-supremacy` + fix `OnBeforePopupAborted`
   (ocultar en Chrome runtime, mismo criterio que OnBeforeClose).

## Estado validado (build titan-candidate, CEF 156) — branch fusionado revalidado

- CTest **17/17** · Connected **2/2** · Alloy **2/2** · permission --connected **exit 0** · drenaje <100 ms.
- VP9 1080p sostenido 45 s: árbol media **1.47% / p95 2.85% / p99 3.62%**, 1706 frames, 0 dropped.
- AV1 1080p: media 7.91% / p95 10.32% (decode software, GTX1650 sin AV1 HW).
- Exp 1 (GPU raster/zero-copy): sin mejora (1.61%→1.67%), descartado/revertido (`EXPERIMENTS-LOG.md`).
- Matriz: H.264/AAC no; VP9/AV1 sí.

## Fase 6 — OAuth (Abacus.AI Google/Apple)

- `OnBeforePopup` (cef_host.cpp:1568) crea popup Chrome child window preservando el opener;
  solo gestos de usuario. `OnBeforePopupAborted` ahora oculta en Chrome runtime (evita AV libcef).
- Causa probable del fallo: Google/Apple **rechazan oficialmente OAuth en navegadores embebidos**
  ("may not be secure"). Alternativa autorizada: abrir OAuth en el **navegador por defecto**
  (externo) con callback por redirección local. Requiere coordinación con Abacus (ventanas/acciones).
- No se suplantan identidades ni se desactivan TLS/SameSite/aislamiento.

## Pendiente (requiere turno de build de Agente 4)

- Rebuild del branch fusionado y re-ejecución Connected/Alloy 2 ciclos + permission.
- Prolongado VP9 1080p30/60 y 4K60 + AV1 equivalente + comparación Chrome (mismo clip).
- Confirmar decodificador real vía chrome://media-internals/GPU (no solo gpu-process).
- Evaluar distribución CEF con H.264/AAC (licencias/redistribución) sin descargas gigantescas.
- Fase 4 (rutas activas/FFI) y Fase 7 (experimentos) con A/B individual.

## Reglas

Sin reducir calidad/FPS/resolución/seguridad; sin flags masivos; sin benchmarks inventados;
evidencia local en reports/ (ignorado); turnos coordinados; sin main/force push.