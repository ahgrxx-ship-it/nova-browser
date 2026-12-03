# GENESIS EVOLUTION — entrega al Agente 4

Rama de entrega publicada (sin push forzado):
`origin/mission-078/genesis-delivery`

Respaldo exacto del trabajo local anterior:
`origin/genesis-backup-5001d38` (commit `5001d38`).

Base: `5f73268` (`mission-071/project-genesis`, último checkpoint integrado).
Nada de otros agentes se ha modificado: la entrega es una rama nueva creada
desde ese checkpoint, con **solo** mis cambios aplicados encima por cherry-pick.
El código de privacidad (`policy/src/privacy.rs`) queda intacto tal como está en
`5f73268`.

## Commits exactos a integrar

1. `a946bc5` — feat(genesis): multi-window registry, tab drag and batch tab commands
2. `3420c9a` — build(genesis): NORT.exe generado con su icono
3. `ae23a34` — test(genesis): sonda real de ventanas y CPU, atajos solo en la ventana activa
4. `2389742` — fix(genesis): la segunda ventana abre en Windows (1410 de clase y de hook, orden del diagnóstico, StartAdditional, DetachTab sin duplicar página)

Orden de integración: el de la lista. Los cuatro son lineales sobre `5f73268`.

## Verificación real (no lógica pura)

Compilación: `NORT.dll` 4.018 MB + `NORT.exe` 4.367 MB, 0 errores C/LNK,
en `build\genesis-candidate\package`.

Sonda `tools/genesis_window_probe.py` sobre el navegador real:

- arranque: 1 ventana, 1 pestaña;
- **Ctrl+N: 2 ventanas**, una con `NORT Home` y otra con la página actual, 1 pestaña cada una;
- clic central sobre una pestaña: 1 → 0 (cierre exacto, sin duplicar);
- CPU en reposo: por debajo del 1 % de un núcleo.

Resultado en JSON: `build\genesis-window-probe.json`.

## Estado por bloques

- BLOQUE 1 (validación real): compilado y ejecutado; menú contextual con un solo
  `TrackPopupMenu` y bombeo de CEF a 16 ms; sin reentrada.
- BLOQUE 2: arrastre para reordenar, clic central, doble clic en franja vacía,
  Shift+rueda, cerrar las demás / a la derecha, mover pestaña a ventana nueva,
  Ctrl+N, arrastrar enlace a la franja.
- BLOQUE 3: ventanas independientes funcionando; perfil, cookies, red y servicios
  compartidos porque el proceso es compartido; transferencia de pestaña por
  reparentado del contenedor CEF vivo.
- BLOQUE 4/5/6: sin avances nuevos en este tramo (no se abren investigaciones nuevas
  por indicación del usuario).

## Pendiente conocido

- Mover pestaña entre ventanas (`DetachTab`) no está cubierto por la sonda: falta
  una prueba automática de esa transferencia.
- Arrastrar un enlace fuera de la ventana para crear una ventana nueva: implementado
  en la ruta de arrastre a la franja, sin prueba automática propia.
