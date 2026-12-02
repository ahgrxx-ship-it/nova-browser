# HORIZON — estado de integración (Mission 029)

## Base y rama

- Base real: `mission-028/atlas` (`85a46ad`), navegador CEF/Chromium 156 en
  `spikes/cef-shell`. `main` conserva el scaffold antiguo y no se modifica.
- Rama de trabajo: `mission-029/horizon` (integrada desde `c1571bb`).
- `c1571bb` (scaffold Rust de 3 228 líneas, 88 pruebas) se conserva en el
  historial. Su modelo `tabs/collection.rs` no se fusiona: duplicaba el
  `TabManager` real. Solo se reutilizan sus reglas (fijadas contiguas, pila de
  cierre acotada, búsqueda por título/URL, semillas de espacio), reimplementadas
  sobre el modelo C++ que sí controla el navegador.

## Auditoría de ATLAS

- `TabManager` C++ (`tab_manager.h/.cpp`) es el único modelo de pestañas; el
  `src/tabs/manager.rs` de Atlas es política sin shell y no se toca.
- Ctrl+F/P/S y F3 ya existían en `page_commands.h` + `cef_page_commands.cpp`:
  Chrome Runtime usa comandos nativos; Alloy dispone de `FindInPage`.
- Importación de favoritos (HTML/JSON) y exportación ya existen en
  `browser_data`/`storage` (`PreviewImport`, `ApplyImport`, `ExportBookmarks`).
- Buscadores: Google/DuckDuckGo mediante `UseGoogleSearch()` y `omnibox.rs`.
- Audio: CEF 156 expone silencio (`SetAudioMuted`), no "reproduciendo audio".
- PiP y vista dividida no tienen API Alloy ni contenedor doble en el shell.

## Integrado en el modelo real

- Ctrl+Shift+T: pila de cierre (25 entradas) con título, URL, fijada y grupo;
  reapertura como pestaña pendiente que el shell materializa.
- Pestañas fijadas contiguas al principio; desfijar devuelve al primer hueco.
- Duplicar: copia metadatos tras el origen, sin crear vista hasta el bind.
- Grupos: identificador estable por pestaña, sin reordenar; marcador `▣`.
- Búsqueda de pestañas: `TabManager::Search`, insensible a mayúsculas.
- Espacios de trabajo: instantánea con nombre (8 espacios, 64 pestañas),
  reapertura como pestañas pendientes; 3 accesos visibles en el menú.
- Silencio por pestaña mediante `CefBrowserHost::SetAudioMuted`.
- Menú NORT: reabrir, duplicar, fijar/desfijar, silenciar, guardar espacio y
  abrir espacios; indicadores `•` fijada, `▣` grupo, `×` silenciada.

## Integrado en el shell

- Ctrl+F en Alloy: barra nativa (`find_bar.cpp`) que envía el texto a
  `FindInPage`; F3/Shift+F3 repiten con la última consulta. Chrome Runtime
  conserva su burbuja nativa.
- Ctrl+Shift+A: selector de pestañas con filtro en vivo sobre
  `TabManager::Search`; Enter o doble clic selecciona la pestaña.
- Nuevos archivos Win32 sin CEF: `find_bar.h/.cpp`; añadidos a `CMakeLists.txt`.

## Pruebas ejecutadas en Cloud (Linux x64)

- `cargo test --locked`: 24 pruebas, 0 fallos (núcleo Rust de Atlas).
- `tab_manager_test` (g++ 13, C++20): modelo completo, incluidos cierre,
  fijadas, duplicado, grupos, búsqueda, espacios, audio y regresiones previas.
- `page_commands_test` (g++ 13): atajos de contenido y de pestañas.
- No se ha compilado ni ejecutado Windows/CEF en Cloud: sin MSVC, SDK ni
  cabeceras CEF. La compilación real corresponde al CI Windows y a Codex.

## Límites declarados

- CI Windows: ejecución solicitada al publicar; este host no puede leer sus
  resultados (sin token/API). No se afirma compilación ni ejecución local de
  NORT.
- La barra de búsqueda no muestra recuento de coincidencias: requeriría
  `CefFindHandler`; pendiente de validar en CI antes de afirmarlo.
- Persistencia de fijadas, grupos y espacios en SQLite: pendiente (Fortress);
  hoy viven en memoria de sesión y el guardado de sesión mantiene solo URL,
  título y activa.
- Indicador de audio en reproducción: CEF Alloy no lo expone; solo silencio.
- PiP: sin API Alloy compatible; no se simula. Vista dividida: el shell usa un
  contenedor por pestaña; requiere trabajo de composición (Gravity/Codex).
- Impresión/guardado: ruta existente de Atlas (CEF nativo); sin cambios.

## Coordinación

- Gravity: controles Eclipse para barra de búsqueda, selector, fijadas y
  grupos; el backend y los atajos ya están expuestos.
- Codex: compilación integrada, acceso directo definitivo y verificación de
  `CefBrowserHost::SetAudioMuted`/`FindInPage` en el runtime fijado.
- Phantom: consumo de la pila de cierre y de espacios (8 × 64 metadatos).
- Fortress: esquema de persistencia de fijadas/grupos/espacios.


## Validaci�n integrada ATLAS � 2 diciembre 2026

ATLAS incorpor� dc92504 y cd962bb selectivamente, conservando el zoom oficial
CEF y los identificadores de atajos ya usados por las pruebas. Compilaci�n
Windows MSVC completa aprobada. CTest 5/5, incluidos los nuevos casos del
TabManager. Dos ciclos reales en Alloy aprobaron: barra Find nativa, callback
CEF con coincidencias para texto sint�tico, zoom in/out/reset, reapertura de
pesta�a cerrada, HTTPS, favoritos, sesiones y cierre sin procesos residuales.

La consulta se limita a 4096 unidades UTF-16 y no se trunca a 511; cambiarla
inicia b�squeda nueva. BrowserCommands expone SearchPage/StopPageSearch y
PageZoomPercent. El recuento de coincidencias se verifica mediante el callback
real del motor en perfiles aislados; todav�a no se muestra en la barra.

Grupos, espacios, fijadas y silencio tienen pruebas del modelo; sus recorridos
completos de interfaz y persistencia ampliada siguen pendientes. Connected y
redirecci�n 127.0.0.1 a localhost contin�an bloqueados. No se declaran resueltos.
