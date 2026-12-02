# LEVIATHAN — backlog técnico

Auditoría M0044 sobre `mission-044/project-leviathan` (base Horizon `00f8697`).
Clasificación: **P0** compilación/pérdida de datos/seguridad/función esencial;
**P1** rendimiento/incompatibilidad/bloqueos; **P2** optimizaciones y funciones
importantes; **P3** mejoras secundarias.
Estados: IMPLEMENTADO · INTEGRADO · PROBADO · VERIFICADO · BLOQUEADO.

## P0

| ID | Componente | Problema y evidencia | Estado | Siguiente paso |
|---|---|---|---|---|
| L-001 | Shell C++ completo | Sin MSVC/CEF/SDK de Windows en Cloud no se compilan `native_shell.cpp`, `cef_host.cpp`, `main_menu.cpp`; CI no es legible sin token. | BLOQUEADO | Codex/Sentinel: `build.ps1` + CTest en Windows. |
| L-002 | Sidebar | Panel izquierdo defectuoso (rectángulos, franja, botones) eliminado en M0040; no quedan símbolos `NortSidebar`/`SidebarProc`/`LayoutSidebar`/`kSidebar*`. | IMPLEMENTADO + INTEGRADO; guard PROBADO en Linux | Verificación visual Windows de maximizar/Snap/DPI/F11. |
| L-003 | Home | El botón Home quedaba inerte (`nort://home` rechazado) y un enlace restaurado sin `/` final no servía la página. Ahora `OpenHome` materializa la pestaña pendiente y `StartPageFactory` acepta ambos orígenes. | IMPLEMENTADO + INTEGRADO | Probar en Windows el primer arranque y la restauración. |
| L-004 | Home · wallpaper | La imagen local se guardaba como `blob:` y moría con la pestaña: la sesión siguiente mostraba fondo vacío. Los valores persistidos llegaban sin validar a CSS. Ahora se reduce a ≤2560 px, se codifica WebP, se guarda como data URL acotada y se sanea al cargar. | IMPLEMENTADO + PROBADO (`home_settings_test`) | Verificar selección/recarga con una imagen real en Windows. |
| L-008 | Home · CSP | El CSP `default-src 'none'` bloqueaba cualquier imagen `data:` o `blob:`: el fondo local nunca podía verse. Añadido `img-src 'self' data:`; el wallpaper se limita a imágenes locales codificadas (sin URL remotas). Guard `home_csp`. | IMPLEMENTADO + PROBADO (guard) | Confirmar el render en Windows. |
| L-005 | Home · ajustes | `source`, `fit`, `pos` y porcentajes corruptos en localStorage podían dejar el fondo en blanco o CSS inválido. Saneado con listas blancas y límites. | IMPLEMENTADO + PROBADO | — |
| L-006 | Menú | El panel no tenía acceso a Feather aunque el motor existe; Ctrl+K tampoco lo ofrecía. Añadidas sección RENDIMIENTO, fila 40 y comando de palette. | IMPLEMENTADO + INTEGRADO (sin compilar) | Compilar y comprobar apertura/cierre en Windows. |
| L-007 | Regresión sidebar | Nada impedía reintroducir el panel eliminado. `tests/no_sidebar.cmake` falla si reaparece cualquiera de sus símbolos; ejecutado con CMake 4.5.1 (OK y fallo inducido comprobado). | PROBADO | Se ejecuta en CTest Windows. |

## P1

| ID | Componente | Problema y evidencia | Estado | Siguiente paso |
|---|---|---|---|---|
| L-101 | CI | Sin credenciales de GitHub no se leen Actions ni se abre PR. Añadido `leviathan-contracts` (Linux, sin CEF) con las pruebas puras y guards; su primera ejecución no se ha podido observar. | PARCIAL / NO VERIFICADO | Revisar la primera ejecución en GitHub. |
| L-102 | Sesión/Home | Carrera histórica: el modo persistente observa Home antes de que el frame esté listo (KNOWN-ISSUES 46326957619). `OpenHome` evita la carrera inicial, pero no se ha reproducido en Windows. | PARCIAL | Reproducir con el arnés `smoke.ps1 -Persistent`. |
| L-103 | Command Center | No busca historial ni favoritos; solo pestañas, espacios, recientes y comandos. Requiere consultas asíncronas a `BrowserData` y cancelación de seriales. | PENDIENTE | Diseñar resultados con `Op::History`/`Bookmarks` y caché acotada. |
| L-104 | Tira de pestañas | Grupos plegados son metadato: la tira usa índices de `TabCtrl`, así que ocultar pestañas rompería la selección. | PENDIENTE | Migrar la tira a identificadores antes de plegar visualmente. |
| L-105 | Persistencia | Fijadas, grupos, selección y espacios no se guardan; solo URL, título y activa. Depende de Fortress. | BLOQUEADO | Esquema y migración en `storage.rs` con pruebas de reapertura. |
| L-106 | Zoom | El nivel se aplica al contenido, pero no se persiste por sitio. | PENDIENTE | Guardar por origen en SQLite y reaplicar en `OnLoadEnd`. |
| L-107 | Home · accesos | El editor no lista ni permite borrar accesos existentes (`#rows` sin usar); solo añade hasta 12. | PENDIENTE | Renderizar filas con borrado y confirmación. |

## P2

| ID | Componente | Problema y evidencia | Estado |
|---|---|---|---|
| L-201 | Menú | Faltan Privacidad (Shield/permisos) y Estadísticas porque no existen handlers reales; añadirlas sería decorativo. | PENDIENTE de motor |
| L-202 | Búsqueda de pestañas | `Fold` usaba `towlower` (locale "C"): Ñ/Á/Ü no se plegaban. En Windows usa `CharLowerBuffW` (locale del hilo); prueba solo en Windows. | IMPLEMENTADO (prueba Windows pendiente) |
| L-203 | Espacios | `OpenWorkspace` podía desbordar `int` al sumar `first_id + index`. Corregido y cubierto por regresión. | PROBADO |
| L-204 | Storage FFI | `ApplyImport` consumía el preview antes de validar la clave. Ahora un `key` erróneo lo conserva para reintentar. | IMPLEMENTADO (sin prueba FFI específica) |
| L-205 | Menú | `Measure` con `max_height` menor que cabecera+pie deja `content_bottom < content_top`; no rompe (todo se recorta), pero conviene fijar un mínimo. | PENDIENTE |
| L-206 | Rust raíz | `src/diagnostics` y `src/resources/mod.rs` son esqueletos; no hay profiler propio en el crate raíz (CoreX vive aparte). | ACEPTADO |

## P3

| ID | Componente | Problema | Estado |
|---|---|---|---|
| L-301 | Arranque | No hay medición de tiempo a primera interacción en Windows; el arnés existe pero no se ejecutó. | BLOQUEADO por hardware |
| L-302 | Extensiones | Solo se abre `chrome://extensions`; instalación/persistencia MV3 sin validar. | BLOQUEADO |
| L-303 | Shield | Sin motor de filtros; no se simula. | BLOQUEADO (Spectre) |

## Evidencia de esta rama

- `home_settings_test`: 30+ aserciones de saneado/URL, OK.
- `no_sidebar`: OK y fallo inducido verificado.
- `tab_manager`, `menu_layout`, `page_commands`: OK con `-Wall -Wextra -Werror`.
- `cargo fmt/check/test --locked`: 29/29.
- Sin compilación Windows/CEF: todo lo C++ de esta lista queda INTEGRADO, no VERIFICADO.
