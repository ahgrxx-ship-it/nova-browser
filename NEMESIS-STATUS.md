# PHANTOM NEMESIS — Estado M0064

Rama: `mission-064/phantom-nemesis` (desde `mission-063/cpu-oblivion` `b97bde1`).
Directorio: `Desktop\nort\worktrees\oblivion`.
Build: `Desktop\nort\build\oblivion-candidate\package`.

## FASE A — Profilerado real (herramienta nueva)

`tests/profile_tree.py`: lanza NORT, muestrea el árbol completo dos veces,
calcula CPU por PID y **identifica el tipo de proceso Chromium** por command
line (`--type=renderer|gpu-process|utility|...`). Salida JSON por proceso y
por tipo. Sin perfil personal, sin GPU/vídeo.

Medición idle home (12 s, 1 pestaña) — distribución por tipo:
- browser (shell+CEF): 1,5–2,9% máquina (9–18% un core), 85–91 hilos.
- renderer: 1,0–1,5% máquina (7,9% un core).
- gpu-process: 0,24–0,48% máquina, 49 hilos.
- utility: 0,07–0,41% máquina.

**Demostrado**: el proceso browser (mayor consumidor propio) es CEF/Chromium
(85–91 hilos); nuestro shell solo añade **2 hilos event-driven** (feather
observer + storage worker bloqueante `recv()`), sin polling ni busy-wait.
Los `sleep(5ms)`/`thread::spawn` de `storage_ffi.rs` están en `#[test]`, no en
producción.

## FASE B/C — Arquitectura y recuperación

- **Opt 3 perdida en REBIRTH**: `CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS)`
  se ejecutaba en CADA tick del feather observer. Restaurada: snapshot, mapa
  de padres e ids se refrescan **cada 4 ticks** (20–120 s), reutilizando la
  caché entre medias. Elimina ~75% de la enumeración system-wide del proceso
  browser. Impacto CPU ~0,03% máquina (bajo el ruido de medición).
- Confirmadas presentes: Opt 1 (caché `known_own`), Opt 2 (backoff idle 30 s),
  scheduler Condvar, storage worker bloqueante, omnibox debounce 150 ms.
- Home sin animación continua (solo `island-in` 220 ms one-shot).

## FASE D — Validación

- Build Release OK · ctest 15/15 · Rust 67/67 · arranque real OK.
- El micro-opt Opt 3 no es medible por encima del ruido de arranque (muestras
  cortas + carga del sistema). No se inventan resultados.

## Realidad del 30,1% en YouTube

- La captura (19% + 6,9% + 2,3% + 1,8%) corresponde al pipeline de vídeo de
  Chromium: renderer (decode) + gpu-process (composición) + browser. Reducirlo
  exigiría bajar FPS/resolución/JS o ralentizar páginas — prohibido.
- El shell propio contribuye ~1–3% máquina en reposo; ya minimizado.

## Pendiente

- Perfilado ETW/WPR por hilo/función (requiere sesión interactiva).
- No se toca diseño, acceso directo, main ni carpetas dispersas.