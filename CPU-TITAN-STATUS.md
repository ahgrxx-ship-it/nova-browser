# FORTRESS TITAN — Estado (M0065 · Agente 2)

Rama `mission-065/fortress-titan` (worktree `nort/worktrees/oblivion-fortress`).
Base PROJECT REBIRTH. Sin tocar `main` ni el acceso directo. Prioridad CPU.

## Dato de partida (captura del usuario, no controlada)

30,1% CPU en captura de YouTube. Distribución: P1 19% · P2 6,9% · P3 2,3% · P4 1,8%.
No se conoce la función/causa. No es benchmark controlado.

## Mapa de procesos NORT (medido, CIM CommandLine)

`browser` (raíz) · `gpu-process` · `renderer` ×3 · `utility` ×4 (network + storage + …).
→ **La aceleración GPU está activa** (existe `gpu-process`); no es render 100% software.

## Limitación de medición en este entorno (bloqueo real)

Todos los intentos de reproducción activa (URL de YouTube, mp4 directo, página local con
`<video autoplay muted loop>` + activación de ventana foreground) dan **CPU ≈ idle**
(0,16–1,44% árbol). Causa: la ventana NORT no queda visible/en primer plano en la sesión
automatizada → Chromium aplica **occlusion/throttling** y no decodifica/compone. No es
reproducible aquí; la captura del 30% es la referencia real.

## Baseline idle (reproducible)

- Idle 5 pestañas: **2,45% máquina** (14,68% de 1 núcleo); raíz browser dominante.
- Render windowed (`SetAsChild`): NORT no copia fotogramas; sin timers continuos propios.

## Plan de optimización (gated por evidencia, orden por impacto esperado)

1. **Sesión interactiva real** (máquina del usuario, ventana visible, 144 Hz): reproducir
   YouTube 1080p60/4K60 y medir árbol con `cpu_tree_probe.py` (varias muestras) → confirmar
   qué proceso es el 19% y su tipo (browser vs renderer vs gpu).
2. **chrome://gpu** en NORT: verificar compositing (hardware vs software), rasterización HW,
   y si VP9/AV1 se decodifican por HW. GTX 1650 (Turing) decodifica H.264/VP9 por HW, **no AV1**.
3. **A/B de flags CEF seguros** (sin bajar calidad/FPS/seguridad), midiendo antes/después con
   el mismo harness: p.ej. `--ignore-gpu-blocklist`, preferencia de HW decode, y desactivar
   throttling de background solo si la evidencia lo justifica.
4. **Comparar NORT vs Chrome** con el mismo clip/perfil aislado.
5. Solo tras evidencia: aplicar al navegador real, compilar (turno coordinado con Codex),
   probar y re-medir; commit por bloque.

## Entregables de este turno

- `tools/cpu-oblivion/autoplay_probe.py`: harness acotado de reproducción local (autoplay/loop,
  sirve clip local, activa ventana, muestrea árbol, cierra solo lo lanzado). Listo para A/B.
- `cpu_tree_probe.py` / `benchmark_tree.py` (canónicos) reutilizados.
- `.gitignore`: `reports/` (evidencia local, no commiteada).

## Reglas respetadas

Sin flags experimentales a ciegas; sin desactivar sandbox/TLS/aislamiento/JS; sin bajar
FPS/resolución; sin limitar CPU; sin inventar resultados; sin tocar main/force push;
worktree ligero central; sin saturar RAM (mediciones acotadas, procesos cerrados).