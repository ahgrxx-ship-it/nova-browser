# FORTRESS TITAN — Estado (M0065 · Agente 2)

Rama `mission-065/fortress-titan` (worktree `nort/worktrees/oblivion-fortress`).
Base PROJECT REBIRTH. Sin tocar `main`, acceso directo ni seguridad.

## Corrección de conclusiones previas (review Codex)

- El harness anterior NO navegaba al fixture (`Popen([exe])` sin URL) → **retirada** la
  conclusión de "oclusión". No estaba probada.
- Existir `gpu-process` NO prueba Video Decode por hardware → **retirada** esa conclusión.
- Cierre: ahora graceful primero, force solo como respaldo acotado; evidencia conservada.

## Harness de reproducción (listo, con evidencia real)

`tools/cpu-oblivion/autoplay_probe.py`:
- Sirve página local que hace `autoplay muted loop` de un clip y **auto-reporta** estado
  (currentTime, videoWidth/Height, `getVideoPlaybackQuality` frames/dropped, `canPlayType`,
  `error`) por POST a `/stats`.
- Lanza NORT **con la URL del fixture como argumento** (argv[1]).
- Cierre acotado (graceful → force). Reutiliza el medidor canónico vía `--probe PATH`
  (no define un segundo medidor).

### Evidencia de reproducción real (VP9/WebM 1080p)

`currentTime` 0.804 → 9.815 s (avanza 9.011 s) · **1920×1080** · **358–477 frames** ·
`errors: []` · `playing: true` · cierre `graceful`.

## Hallazgo principal (no especulativo)

Matriz `canPlayType` del build CEF actual:

| Códec | Resultado |
|---|---|
| H.264 (`avc1`) | `""` → **NO soportado** |
| AAC (`mp4a`) | `""` → **NO soportado** |
| VP9 | `probably` |
| AV1 | `probably` |

→ El CEF "minimal" **no incluye códecs propietarios (H.264/AAC)**. YouTube sirve VP9/AV1
(sí soportados), pero **AV1 no tiene decode HW en GTX 1650 (Turing)** → si YouTube sirve AV1,
el decode es por **software** (CPU alta). H.264 HW no existe en este build. Esto es una
dirección real y medible del consumo de CPU, no una hipótesis sobre la GPU.

## Baseline (reproducible)

- Idle 5 pestañas: **2,45% máquina** (14,68% de 1 núcleo), raíz browser dominante.
- Render windowed (`SetAsChild`): NORT no copia fotogramas; sin timers continuos propios.

## Siguientes pasos (sin tocar cef_host.cpp CloseWindow/permisos de Codex)

1. Medir CPU de reproducción VP9 real con el medidor canónico (`--probe`) **tras** el build
   nemesis-candidate de Codex (no benchmarks hasta que termine).
2. Confirmar vía `chrome://gpu` el estado HW decode y si AV1 se decodifica por software.
3. Evaluar (nivel build/CEF, Codex) habilitar códecs propietarios para H.264 HW, o preferir
   VP9 HW sobre AV1, midiendo antes/después con el mismo harness.
4. Comparar NORT vs Chrome con el mismo clip/perfil aislado.

## Reglas respetadas

Sin flags a ciegas; sin desactivar sandbox/TLS/aislamiento/JS; sin bajar FPS/resolución;
sin limitar CPU; sin inventar; sin tocar main/force push; worktree central; RAM acotada.