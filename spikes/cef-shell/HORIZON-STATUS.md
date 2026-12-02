# HORIZON — estado de integración (M0029 + M0031 + M0037 + M0040 + M0044)

## M0044 — Project Leviathan (rama `mission-044/project-leviathan`)

- Auditoría en `LEVIATHAN-BACKLOG.md`, estado en `LEVIATHAN-STATUS.md`,
  mediciones en `LEVIATHAN-BENCHMARKS.md`, entrega en
  `LEVIATHAN-INTEGRATION.md`.
- **Home · fondo persistente**: la imagen local se guardaba como `blob:` y
  desaparecía al recargar; ahora se reduce a ≤2560 px, se codifica WebP y se
  guarda como data URL acotada. Ajustes y URL se sanean al cargar (listas
  blancas, límites, rechazo de `javascript:`, `blob:`, `nort.invalid` y
  comillas/ángulos). Probado con `home_settings_test` (Node).
- **Feather accesible**: sección RENDIMIENTO en el menú (fila 40) y comando
  en Ctrl+K; el lambda de estadísticas se extrajo a `ShowFeather()` sin
  duplicarlo.
- **CSP de Home**: `default-src 'none'` bloqueaba las imágenes `data:`/`blob:`
  del fondo; se añadió `img-src 'self' data:` y el wallpaper queda limitado a
  imágenes locales codificadas. Guard `home_csp`.
- **Regresión de sidebar**: `tests/no_sidebar.cmake` falla si vuelve cualquier
  símbolo del panel eliminado; probado con CMake 4.5.1, incluido un fallo
  inducido.
- **TabManager**: `OpenWorkspace` rechaza el desbordamiento de ids y tiene
  regresión. Storage FFI conserva el preview de importación si la clave no
  coincide.
- CTest suma `home_settings` (si hay Node) y `no_sidebar`.
- Sin compilación Windows/CEF ni CI en este host: los cambios de
  `cef_host.cpp`/`main_menu.cpp` quedan INTEGRADOS, no verificados.

## Base y rama

- Navegador real: `spikes/cef-shell` sobre `mission-028/atlas` (`85a46ad`),
  CEF/Chromium 156, Win32 y SQLite. `main` no se toca.
- Rama: `mission-029/horizon`. `c1571bb` se conserva como primer padre del
  merge; su modelo Rust de pestañas se retiró por duplicar `TabManager`.
- Modelo único: `spikes/cef-shell/src/tab_manager.{h,cpp}`.

## M0040 — NORT Clean

### Implementado

- **Sidebar eliminada por completo** (no oculta): fuera `CreateSidebar`, la
  ventana `NortSidebar`, sus botones, `SidebarProc`, `DrawSidebar`,
  `LayoutSidebar`, `SetSidebarVisible`/`ToggleSidebar`,
  `SetSidebarPosition`, sus tooltips, callbacks de `WM_SIZE`/
  `WM_WINDOWPOSCHANGED` y las constantes `kSidebar*`. No se crea ningún HWND
  lateral ni se registra clase: no hay franja, rectángulos ni repintados
  asociados. `Layout` usa el ancho completo del cliente.
- **Home funcional**: `OpenHome` carga `https://nort.invalid/` directamente,
  sin pasar por el resolvedor del omnibox (que rechazaba `nort://home` y
  dejaba el botón inerte). Fila «Home» en el menú y `Alt+Home`.
- **Motor de búsqueda correcto**: la plantilla usa DuckDuckGo por defecto y
  CMake genera la variante Google; la variante española de Google ya parte de
  la de Google (antes se generaba desde la plantilla base).
- **Menú reorganizado** en NAVEGACIÓN (Home, Favoritos, Historial, Descargas,
  Restaurar sesión), PESTAÑAS (reabrir, duplicar, fijar, silenciar, buscar,
  centro de mandos, guardar espacio), ZOOM (acercar/alejar/restablecer),
  ESPACIOS, CUENTA (perfiles, importar, extensiones en Chrome lab), SISTEMA
  (inicio, ajustes) y AYUDA (Acerca de NORT con `ShellAboutW`). Cada fila
  tiene handler real; sin duplicados de Descargas.
- **Reentradas**: `OpenLibrary` ignora una segunda apertura mientras el panel
  modal vive, porque su bucle de mensajes podría recibir otro atajo.
- **Centro de mandos**: añadidos «Abrir Inicio» y «Acerca de NORT» a los
  comandos del palette, con sus atajos.
- **Geometría del menú** extraída a `menu_layout.h` (pura, sin Win32) para
  probar límites de área de trabajo, scroll máximo y DPI en Cloud.
- F11: `NativeShell::ToggleFullscreen` guarda estilo y rectángulo, cubre el
  monitor con `SWP_FRAMECHANGED` y restaura al salir. Se maneja en el hook de
  mensajes (foco en chrome) y en `CefHost::OnPreKeyEvent` (foco en contenido).
- Zoom real CEF: `Ctrl++`, `Ctrl+-`, `Ctrl+0` (teclado principal y numérico)
  usan `CefBrowserHost::GetZoomLevel/SetZoomLevel` con límite −5..+5 y aviso
  de porcentaje en la barra de estado. También en el centro de mandos.
- Correcciones de modelo detectadas en la auditoría: `AssignGroupTo` ya no
  informa de un cambio cuando todos los identificadores ya estaban en el
  grupo (evitaba mensajes falsos y entradas de undo vacías), y `Cycle`
  rechaza un identificador activo inexistente en lugar de calcular un índice
  fuera de rango.
- Menú NORT: con 21 filas (más espacios) supera pantallas de 768 px; se
  recorta a `max_height` y las filas restantes se alcanzan con rueda,
  flechas/Home/End y barra de desplazamiento dibujada; el foco mantiene la
  fila activa visible.
- Home premium: paleta obsidiana/grafito/humo/plata, brújula geométrica,
  buscador compacto, isla flotante de accesos, wallpaper configurable
  (degradado, sólido, abstracto, imagen local) y diálogos con `max-height`,
  scroll y acciones fijas para resoluciones bajas.
- Home accesible: orden de tabulación buscador → enviar → accesos, Esc cierra
  los diálogos nativos y `prefers-reduced-motion` desactiva animaciones y
  transformaciones. El preview del wallpaper ya no lleva `src` vacío (evita
  una petición espuria al documento).
- `Layout` del menú mide sin asignar vectores temporales en cada
  desplazamiento; la lógica vive en `nort::menu::Measure`.

### Integrado

- Reutiliza `TabManager` y los paneles existentes (`Library`, ajustes,
  descargas); no hay modelo de pestañas nuevo ni motor gráfico nuevo.
- `PageCommand` amplía `ZoomIn/ZoomOut/ZoomReset`; los atajos de contenido
  siguen resolviéndose en un único punto (`PageShortcut`).
- El menú conserva todas las funciones que antes ofrecía la barra lateral y
  añade navegación a Home, zoom y Acerca de mediante `BrowserCommands`.
- Sin dependencias externas: el Home sigue siendo HTML/CSS/JS embebido y el
  menú usa Win32/D2D existentes.

### Probado

- `cargo test --locked`: 24/24.
- `page_commands_test` (g++ C++20, `-Wall -Wextra -Werror`): incluye zoom con
  `Ctrl++`, `Ctrl+-`, `Ctrl+0`, rechazo sin Ctrl y `Ctrl+Shift+0`.
- `tab_manager_test` (`-Werror` y ASan/UBSan limpios): modelo completo más
  casos límite nuevos — identificadores desconocidos, duplicar pendientes,
  `Cycle` con menos de dos pestañas, agrupación por lotes idempotente,
  historial de undo acotado y salto de entradas cerradas.
- `menu_layout_test` (g++ `-Werror`): altura natural, recorte al área de
  trabajo (720 y 600 px), rango de scroll, clamping de overscroll y negativos,
  panel vacío y límites degenerados sin geometría negativa.
- `tab_manager_perf_test` con 100/500/1.000 pestañas (200 búsquedas, 100
  reórdenes, orden por título y 20 escaneos de duplicados): 6/12/23 ms de
  búsqueda, 0 ms de reordenación, 0 ms de orden, 0/1/3 ms de duplicados.

### Verificado visualmente (solo Home web)

- Home servido e inspeccionado en navegador Cloud con viewports
  1366×768, 1920×1080 y 1024×600: sin desbordamiento horizontal ni vertical
  (`scrollWidth == innerWidth`), hero centrado, isla de 535 px dentro del
  contenedor de 560 px, buscador de 520 px, fondo obsidiana `#09090B`.
- Diálogo de wallpaper medido a 1024×600: contenido 788 px con ventana de
  562 px; con `max-height` + `overflow:auto` y acciones sticky, «Apply» queda
  visible sin desplazar.
- Movimiento reducido emulado en el navegador: `animation-name: none` en la
  isla y transiciones de 0,00001 s; tabulación y Escape comprobados.
- Variantes del Home generadas como en CMake (DuckDuckGo/Google, EN/ES)
  renderizadas en navegador Cloud: `lang`, `action`, placeholder, logo,
  5 accesos y fondo obsidiana correctos en las cuatro combinaciones; ninguna
  queda vacía ni conserva el marcador `@NORT_COMPASS@`.
- Capturas: `artifacts/home-1366.png`, `artifacts/home-1920.png`,
  `artifacts/home-1024.png`.

### Pendiente

- Compilación y ejecución reales en Windows/CEF (maximizar, Snap, DPI, F11,
  zoom y menú con desplazamiento) — requiere MSVC + CEF de Codex.
- Command Center ampliado (historial, favoritos, ajustes, perfiles, temas).
- Tab Intelligence visual: plegado real de grupos, Ctrl+clic, arrastre,
  pestañas verticales.
- Persistencia de espacios/fijadas/grupos (Fortress).
- Vista dividida/PiP (sin API CEF compatible), Focus Mode, Time Machine y
  Smart Actions.

### Bloqueado

- Cloud no tiene MSVC, SDK de Windows ni cabeceras CEF: `main_menu.cpp`,
  `native_shell.cpp` y `cef_host.cpp` no se compilan aquí.
- Sin token de GitHub no se pueden leer Actions ni abrir PR; Codex compila.

## M0031 — estado por fase

| Fase | Estado | Detalle |
| --- | --- | --- |
| A | parcial | modelo único, Ctrl+F, recuento, menú contextual, Ctrl+Shift+T |
| B | implementado en modelo y menú | grupos, color, plegado, fijadas, duplicado, búsqueda, orden, selección múltiple, movimiento, duplicados, undo, protección de cierre |
| C | parcial | espacios con tipo, renombrar, borrar, recuperar; sin persistencia SQLite |
| D | no | PiP y vista dividida sin API Alloy/contenedor doble; audio solo silencio |
| E | MVP | Ctrl+K: comandos, pestañas, espacios, recientes, todo local |
| F | no | depende de Fortress/Recovery Engine para no duplicar |
| G | no | Focus Mode requiere preferencias persistentes y UI |
| H | no | reglas locales pendientes de diseño de Gravity |
| I | auditoría | Atlas ya importa/exporta favoritos, historial, sesiones e impresión |
| J | parcial | pruebas de latencia con 100/500/1.000 pestañas |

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
- Ctrl+K: centro de mandos local (comandos, pestañas, espacios, recientes,
  zoom).
- Menú NORT: secciones NAVEGACIÓN/PESTAÑAS/ZOOM/ESPACIOS/CUENTA/SISTEMA/
  AYUDA; Home y Alt+Home, reabrir, duplicar, fijar, silenciar, buscar,
  centro de mandos, guardar/abrir espacio, zoom y Acerca de.
- Menú contextual de pestaña: reabrir, duplicar, fijar, silenciar, nuevo grupo
  o quitar del grupo, deshacer, cerrar.
- Marcadores de tira: `•` fijada, `▣` grupo, `×` silenciada.

## Pruebas ejecutadas en Cloud

- `cargo test --locked`: 24/24.
- `tab_manager_test` (g++ C++20): modelo completo, grupos, selección, orden,
  duplicados, undo, espacios y regresiones previas.
- `page_commands_test`: atajos de contenido, pestañas, búsqueda, Ctrl+K y zoom.
- `menu_layout_test`: geometría del menú a 720/600 px, scroll y DPI.
- `tab_manager_perf_test`, 100/500/1.000 pestañas: búsquedas 6/12/23 ms,
  reórdenes 0 ms, orden 0 ms, duplicados 0/1/3 ms.
- No se compiló ni ejecutó Windows/CEF en Cloud. Sin MSVC, SDK ni cabeceras.

## Límites declarados

- CI Windows/CEF: el push dispara `windows.yml` y `cef-prototype.yml` en
  `mission-**`; este host no puede leer resultados ni abrir PR (sin token).
  Codex compila.
- Persistencia de fijadas, grupos, selección y espacios: Fortress. Hoy la
  sesión guarda URL, título y activa.
- Plegado de grupos: metadato listo; ocultar pestañas exige que la tira y la
  selección usen identificadores en lugar de índices (Gravity/Codex).
- Selección múltiple y movimiento entre grupos: modelo y undo listos; faltan
  controles (Ctrl+clic, arrastrar) en la tira.
- Indicador de audio en reproducción: CEF Alloy no lo expone; solo silencio.
- PiP y vista dividida: sin API compatible; no se simulan.
- Focus Mode, Time Machine y Smart Actions: pendientes; no se duplica el
  Recovery Engine de Fortress.
- El Home se verificó como contenido web aislado; no se ejecutó NORT en
  Windows, así que la integración visual final depende de Codex.

## Coordinación

- Codex: compilar, verificar `CefFindHandler`, `SetAudioMuted`, menú con
  scroll, F11/zoom y los menús; actualizar el acceso directo definitivo.
- Gravity: controles de tira (fijadas, grupos plegables, selección múltiple),
  barra de búsqueda y centro de mandos.
- Fortress: esquema para fijadas/grupos/espacios y recuperación.
- Phantom: latencia de tira con muchas pestañas.
