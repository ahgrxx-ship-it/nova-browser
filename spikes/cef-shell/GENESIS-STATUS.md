# M0071/M0078 — GENESIS EVOLUTION: estado

Rama: `mission-071/project-genesis` (rebasada sobre `mission-075/final-strike-integration`).
Compilación real verificada en `C:\Users\Admin\Desktop\nort\build\genesis-candidate\package`:
**NORT.dll 4.006 MB + NORT.exe 4.367 MB**, 0 errores C/LNK.

## BLOQUE 1 — Validación real (COMPILADO Y EJECUTADO)

- `NORT.dll` enlaza y `NORT.exe` se genera con su icono. El navegador arranca
  (ventana `NortShellWindow`, título `NORT Browser | …`, 12 procesos, ~200 MB).
- Sonda real `tools/genesis_window_probe.py` (Win32: enumera ventanas, lee el
  `SysTabControl32`, envía mensajes de ratón y mide CPU del proceso):
  - arranque: 1 ventana, 1 pestaña;
  - clic central sobre la pestaña: 1 → 0 pestañas (cierre exacto, sin duplicar);
  - CPU en reposo medida: 0.0 s de CPU por muestra de 1 s (por debajo del 15 %
    objetivo, coherente con el 0.572 % del checkpoint 82fbad6).
- Menú contextual de enlace: `TrackPopupMenu` único + bombeo de CEF con
  `CefDoMessageLoopWork` cada 16 ms; reentrada cerrada porque el comando se
  ejecuta después de cerrar el menú y con el frame guardado.

## BLOQUE 2 — Comportamiento profesional (implementado)

- Reordenar pestañas: arrastre en la franja con umbral de 4 px, un solo `Move`
  al soltar, guía de destino repintada solo cuando cambia.
- Clic central cierra; doble clic en franja vacía abre pestaña; Shift+rueda
  recorre pestañas.
- Cerrar las demás / cerrar a la derecha (menú de pestaña, comandos 12 y 13),
  resolviendo objetivos desde `TabManager`, nunca desde posiciones del control.
- Mover pestaña a ventana nueva (comando 14) y `Ctrl+N`: la pestaña se transfiere
  reparentando el contenedor CEF vivo (cookies, historial, opener, formularios y
  proceso renderer intactos); no se recrea ningún navegador.
- Arrastrar un enlace a la franja: `CefDragHandler::OnDragEnter` abre el enlace
  en pestaña nueva, en primer plano solo si el puntero está sobre la franja.

## BLOQUE 3 — Multi-window engine

- Un `CefHost` por ventana sobre la misma clase de ventana; registro estático
  `windows_`; el bucle de mensajes solo termina cuando se cierra la última.
- `creating_owner_` evita que una creación concurrente sea adoptada por la
  ventana equivocada; un popup pertenece siempre a la ventana que lo registró.
- Perfil, cookies, almacenamiento, red y servicios Rust siguen siendo únicos:
  el proceso de navegador es compartido.
- **Pendiente**: la creación de la segunda ventana devuelve `start-failed` en la
  prueba automática; el diagnóstico queda expuesto en la barra de estado
  (`No hay una segunda ventana disponible: <motivo>`). Siguiente paso: separar
  la inicialización de datos/sesión del arranque de la primera ventana.

## BLOQUE 4/5/6

- Compatibilidad web y auditoría de CPU de interacción: sin avances nuevos en
  este tramo; se mantiene lo del checkpoint final-strike (0.572 % en reposo,
  ctest 18/18, Rust 68/68).

## Commits para el Agente 4

1. `c60d1f0` menú contextual nativo de enlaces y modelo de clic único.
2. `a93dd75` registro multi-ventana, arrastre de pestañas y comandos por lotes.
3. `b4ef302` NORT.exe generado con icono (`powershell.exe` en lugar del shim `pwsh`).
4. El commit siguiente con la sonda real, el arreglo del hook de teclado
   (solo la ventana activa consume el atajo) y este documento.
