# CPU OBLIVION — Estado M0063

Rama: `mission-063/cpu-oblivion` (desde `mission-058/project-rebirth` `a1aabda`).
Directorio: `Desktop\nort\worktrees\oblivion`.
Build: `Desktop\nort\build\oblivion-candidate\package`.

## Cambio

- `native_shell.cpp` `MessageHook`: `IsChild` (llamada Win32 relativamente cara)
  se calculaba hasta 3 veces por `WM_KEYDOWN`. Ahora se calcula 1 sola vez
  (`in_shell`) y se reutiliza, preservando el orden de cortocircuito original
  (el primer chord que consume el mensaje pone `WM_NULL` y salta el resto).
  Reduce llamadas al sistema por pulsación sin alterar semántica.

## Medición (árbol completo, perfil aislado, 3 rep, 10 s, 5 páginas sintéticas)

| Rep | CPU máquina | CPU 1 core | Renderer (1 proc) |
|----:|------------:|-----------:|------------------:|
| 1 | 1,353% | 8,12% | 2,34 s/10 s |
| 2 | 0,495% | 2,97% | 2,28 s/10 s |
| 3 | 1,145% | 6,87% | 2,16 s/10 s |

- **El renderer de Chromium domina** (2,1–3,3 s CPU por 10 s = 21–33% de un core).
  Es trabajo de la página sintética (layout/raster/animación), no del shell.
- El proceso browser (shell + CEF) usa ~0,5–0,7 s/10 s (~1% máquina).
- Varianza alta: muestras cortas + páginas sintéticas animadas + carga del
  sistema 85–86% (otros procesos). No inferir causa raíz de una tabla corta.
- Sin regresión demostrable del shell; el micro-opt es por teclado (no idle).

## Realidad de CPU sostenida (<15% con multimedia)

- El consumo sostenido en navegación/multimedia está dominado por Chromium
  (renderer layout/JS/raster + GPU). Reducirlo exigiría bajar FPS/resolución/
  JS o ralentizar páginas — **prohibido por las reglas**.
- El shell propio contribuye <1% máquina en reposo; ya minimizado (Feather
  observer 5–30 s, storage worker bloqueante, scheduler Condvar, sin polling).
- Objetivo <15% sostenido depende del contenido y de Chromium, no del shell.

## Verificación

- Build Release OK · ctest 15/15 · Rust 67/67 · arranque real OK.
- Optimizaciones previas (Opt 1/2/3: cachés feather, backoff idle, snapshot
  cada 4 ticks) presentes en REBIRTH y conservadas.

## Pendiente

- Perfilado ETW/WPR por hilo/función del proceso browser para aislar el ~1%
  restante (requiere sesión interactiva; `NORT_TEST_TRACE=1`).
- No se toca diseño, acceso directo, main ni carpetas dispersas.