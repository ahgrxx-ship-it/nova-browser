# CPU OBLIVION — Estado (Agente 2 · FORTRESS CPU EXTREME)

Misión M0063. Base central PROJECT REBIRTH. Rama `mission-063/cpu-oblivion-fortress`
(worktree `nort/worktrees/oblivion-fortress`). Sin tocar `main`, sin acceso directo,
sin carpetas dispersas. Objetivo: CPU sostenida < 15% en uso habitual; 2–5% YouTube 1080p60.

## Entorno y método

- Build central medido: `nort/build/rebirth-candidate/package/NORT.exe` (CEF 156, windowed).
- Harness canónico: `spikes/cef-shell/tests/benchmark_tree.py` (árbol completo, idle),
  `cpu_tree_probe.py` (CPU árbol por PID), `trace_probe.cpp` (Chromium tracing acotado).
- CPU normalizada a capacidad total (6 procesadores lógicos). Evidencia local en `reports/`
  (no se commitea; `.gitignore` actualizado). Sin benchmarks inventados.

## Baseline medido (reales, 2026-12-02)

| Escenario | CPU árbol (máquina) | Notas |
|---|---:|---|
| YouTube video URL, 20 s | **3.06%** | 1 muestra; reproducción no confirmada (posible consent) |
| Idle 5 pestañas, 10 s | **2.45%** (14.68% de 1 núcleo) | raíz browser dominante |

Desglose idle (10 s): proceso raíz browser `2.94 s → 4.28 s` CPU (≈13% de un núcleo),
resto de procesos < 0.8 s. Hilo más caliente = `CrBrowserMain` (~8% de un núcleo).

## Hallazgos

1. **Render windowed** (`cef_host.cpp:1546,2002` `SetAsChild`): NORT no hace `OnPaint`
   ni copia fotogramas; no hay copias redundantes de frame en el lado NORT. El coste idle
   es del compositor/viz de Chromium, no del código propio.
2. **Sin timers continuos en NORT**: las `InvalidateRect` son por evento; único timer
   repetitivo es `kSuggestionTimer` 150 ms solo al escribir en omnibox. `feather_engine`
   usa watchdog 5 s (despreciable).
3. **Sin flags de rendimiento/GPU** en `OnBeforeCommandLineProcessing`
   (`cef_host.cpp:2227`): solo `site-per-process` + `NetworkServiceSandbox`. `command_line_args_disabled=true`.
4. El trace idle (`trace_probe`) queda dominado por el propio `StackSamplingProfiler`
   (artefacto de instrumentación); no atribuye trabajo real de forma fiable.

## Conclusión provisional

El código NORT no es el sumidero de CPU idle; el coste está en Chromium/CEF (compositor).
El objetivo realista es el **uso activo/multimedia** (decode de vídeo), aún no confirmado
con reproducción real. No se aplican cambios de código a ciegas (regla: medir, no inventar).

## Siguientes pasos (medibles)

1. Sesión interactiva: reproducir YouTube 1080p60 y 4K60 reales; confirmar playback
   (autoplay/consent) y medir árbol con `cpu_tree_probe` (varias muestras).
2. Verificar decode por hardware (D3D11/DXVA) y si YouTube sirve VP9/AV1; GTX 1650 (Turing)
   decodifica H.264/VP9 por HW pero **no AV1** → si sirve AV1, decode por software (CPU alto).
3. A/B de flags CEF seguros (sin bajar calidad/FPS/seguridad): p.ej. preferir HW decode,
   `--ignore-gpu-blocklist` si procede, medir antes/después con el mismo harness.
4. Comparar NORT vs Chrome en condiciones equivalentes (mismo vídeo/perfil aislado).
5. Solo tras evidencia, aplicar la optimización al navegador real y re-medir; commit por bloque.

## Reglas respetadas

Sin tocar `main`/acceso directo; sin reducir FPS/resolución/JS/seguridad/sandbox/TLS;
sin limitar CPU artificialmente; sin datos personales (perfiles sintéticos); build central;
coordinación por ramas/worktrees ligeros; commits frecuentes; sin force push.