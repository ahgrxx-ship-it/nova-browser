# HORIZON — estado de integración (M0029 + M0031)

## Base y rama

- Navegador real: `spikes/cef-shell` sobre `mission-028/atlas` (`85a46ad`),
  CEF/Chromium 156, Win32 y SQLite. `main` no se toca.
- Rama: `mission-029/horizon`. `c1571bb` se conserva como primer padre del
  merge; su modelo Rust de pestañas se retiró por duplicar `TabManager`.
- Modelo único: `spikes/cef-shell/src/tab_manager.{h,cpp}`.

## Estado por fase M0031

| Fase | Estado | Detalle |
| --- | --- | --- |
| A | parcial | modelo único, Ctrl+F, recuento, menú contextual, Ctrl+Shift+T; PR/CI CEF dependen de GitHub |
| B | implementado en modelo y menú | grupos, color, plegado, fijadas, duplicado, búsqueda, orden, selección múltiple, movimiento, duplicados, undo, protección de cierre |
| C | parcial | espacios con tipo, renombrar, borrar, recuperar; sin persistencia SQLite |
| D | no | PiP y vista dividida sin API Alloy/contenedor doble; audio solo silencio |
| E | MVP | Ctrl+K: comandos, pestañas y espacios, recientes, todo local |
| F | no | depende de Fortress/Recovery Engine para no duplicar |
| G | no | Focus Mode requiere preferencias persistentes y UI |
| H | no | reglas locales pendientes de diseño de Gravity |
| I | auditoría | Atlas ya importa/exporta favoritos, historial, sesiones e impresión |
| J | parcial | pruebas de latencia con 500 pestañas |

## Integrado en el modelo real

- Pila de cierre (25) con título, URL, fijada y grupo; Ctrl+Shift+T reabre.
- Fijadas contiguas al frente; desfijar devuelve al primer hueco.
- Duplicar conserva metadatos y espera al bind del navegador CEF.
- Grupos con nombre, color 0..8, plegado y borrado sin cerrar pestañas.
- Selección múltiple acotada a identificadores existentes; se conserva al
  materializar una pestaña pendiente y se poda al cerrar.
- Movimiento dentro del bloque (fijadas/no fijadas); orden por título o URL.
- Detección de duplicados normalizando mayúsculas, `/` final y fragmento.
- Undo acotado (20) para fijar, agrupar y mover; las pestañas cerradas se
  recuperan con la pila de cierre.
- Espacios: tipo (estudio, trabajo, gaming, personal, custom), renombrar,
  borrar con recuperación acotada (5), apertura como pestañas pendientes.
- Silencio por pestaña (`SetAudioMuted`), audible/mute en el modelo.

## Integrado en el shell

- Ctrl+F en Alloy abre barra nativa y usa `FindInPage`; F3/Shift+F3 repiten.
  `CefFindHandler::OnFindResult` alimenta el recuento `activa/total`.
- Ctrl+Shift+A: selector de pestañas con filtro.
- Ctrl+K: centro de mandos local (comandos, pestañas, espacios, recientes).
- Menú NORT: reabrir, duplicar, fijar, silenciar, guardar/abrir espacio,
  buscar pestañas, centro de mandos.
- Menú contextual de pestaña: reabrir, duplicar, fijar, silenciar, nuevo grupo
  o quitar del grupo, deshacer, cerrar.
- Marcadores de tira: `•` fijada, `▣` grupo, `×` silenciada.

## Pruebas ejecutadas en Cloud

- `cargo test --locked`: 24/24.
- `tab_manager_test` (g++ C++20): modelo completo, grupos, selección, orden,
  duplicados, undo, espacios y regresiones previas.
- `page_commands_test`: atajos de contenido, pestañas, búsqueda y Ctrl+K.
- `tab_manager_perf_test`, 500 pestañas: 200 búsquedas 15 ms, 100 reórdenes
  0 ms, orden por título 0 ms, 20 escaneos de duplicados 1 ms.
- No se compiló ni ejecutó Windows/CEF en Cloud. Sin MSVC, SDK ni cabeceras.

## Límites declarados

- CI Windows/CEF: el push dispara `windows.yml`; `cef-prototype.yml` solo en PR.
  Este host no puede leer resultados ni abrir PR (sin token). Codex compila.
- Persistencia de fijadas, grupos, selección y espacios: Fortress. Hoy la
  sesión guarda URL, título y activa.
- Plegado de grupos: metadato listo; ocultar pestañas exige que la tira y la
  selección usen identificadores en lugar de índices (Gravity/Codex).
- Selección múltiple y movimiento entre grupos: modelo y undo listos; faltan
  controles (Ctrl+clic, arrastrar) en la tira.
- Indicador de audio en reproducción: CEF Alloy no lo expone; solo silencio.
- PiP y vista dividida: sin API compatible; no se simulan.
- Recuento de búsqueda sin probar en runtime: requiere `CefFindHandler`.
- Focus Mode, Time Machine y Smart Actions: pendientes; no se duplica el
  Recovery Engine de Fortress.

## Coordinación

- Codex: compilar, verificar `CefFindHandler`, `SetAudioMuted` y los menús;
  actualizar el acceso directo definitivo.
- Gravity: controles de tira (fijadas, grupos plegables, selección múltiple),
  barra de búsqueda y centro de mandos.
- Fortress: esquema para fijadas/grupos/espacios y recuperación.
- Phantom: latencia de tira con muchas pestañas.
