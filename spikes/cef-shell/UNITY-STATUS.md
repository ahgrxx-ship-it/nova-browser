# UNITY — estado

Rama: `mission-050/project-unity`, desde `mission-044/project-leviathan`
(`760bc1b`). No se modificó `main` ni ramas de otros agentes. Cambios locales
ajenos (Sync) siguen sin commit.

## Integrado: bloque UNITY-1

| Commit | Origen | Contenido | Prueba |
|---|---|---|---|
| `c34fd57` | Nexus `91454b6` | `privacy.rs`, `recovery.rs`, FFI v6, auto-recuperación de apertura | policy 51/51 |
| `5532f23` | Sentinel `eead33d` | arnés QA Windows P0/P1/fases A-B-C | importado; no ejecutado |
| `41f28da` | Phantom `deed4b4` | cache de PIDs propios en Feather | policy 55/55 |
| `5e629c8` | Phantom `04777f4` | backoff del observador al minimizar | policy 55/55 |
| `b3fd3ce` | Fortress `0a58595` | `maintenance.rs` (stats, poda, compactación) | policy 55/55 |
| `cbf4149` / `1d04d30` | Fortress/Phantom | handoff y ownership | — |
| `88624fd` | Phantom | cache `(pid, creation_time)` en Feather | policy 55/55 |

Conservado de LEVIATHAN: Home con wallpaper persistente y CSP correcta, guards
de sidebar/CSP, Feather en menú/palette, overflow de espacios y preview de
importación.

## Integrado: bloque UNITY-2 (consumer real)

| Commit | Contenido | Prueba |
|---|---|---|
| `dd11f09` | FFI 26-28 (mantenimiento), `BrowserData::Op` 21-28 y panel **Privacy and storage** en menú (41) y palette (Ctrl+K): permisos por sitio, inventario, borrado selectivo, copia, estadísticas, poda y compactación | policy 55/55, contrato FFI 28 ops |
| `bdda850` | Zoom por sitio persistente (esquema v7, operaciones 29-30, guardado tras Ctrl +/- y reaplicación al terminar la carga) | policy 56/56, contrato FFI 30 ops |
| `98a8031` | CI Linux dispara en `mission-**`; retirado un acceso público de Feather sin consumidor | YAML válido |
| `bbe81b1` | Home: el editor ya lista y borra accesos guardados (confirmación en dos pasos, lista vacía persistida) | Node `home_settings` |
| Command Center | Historial y favoritos asíncronos en el palette, con recarga al llegar cada serial | compila Windows |
| Permisos | `CefPermissionHandler` aplica los permisos guardados de cámara, micrófono, ubicación y notificaciones; ASK pregunta y persiste; origen ilegible se deniega; un BLOCK guardado deniega el prompt completo aunque mezcle permisos no gestionados | compila Windows; 56/56 Rust; `permission_policy` 25 casos |
| Extensiones | **Bloqueado por la plataforma**: CEF 156 ya no expone `LoadExtension`/`CefExtensionHandler`. Solo `--load-extension` al arrancar (Chrome runtime) | cabeceras verificadas |
| docs | este informe, matriz y backlog | — |

Correcciones de backend encontradas al conectar la UI:

- `PrivacySet` nunca podía escribir cámara: la validación rechazaba `key=0`
  antes de llegar a `privacy::set`. Ahora cámara/micrófono/ubicación/
  notificaciones usan 0-3 y `set` rechaza tipos fuera de rango.
- `clear_site` borraba por subcadena: una URL con el host en su query perdía
  datos. Ahora compara la autoridad parseada y borra por `id`.
- `GameSense()` era un acceso público sin llamadas; su comportamiento (EcoQoS y
  veto de restauración) ya se consume dentro del motor.

## P0 corregido: permisos combinados no pueden saltarse un bloqueo

`CefPermissionPromptCallback::Continue` responde a **todo** el prompt a la vez.
La versión anterior devolvía `false` (manejo por defecto de Chromium) cuando el
prompt mezclaba ubicación/notificaciones con cualquier otro tipo, de modo que un
sitio con ubicación en **Block** podía recibirla si Chrome mostraba su propio
diálogo y el usuario aceptaba. Lo mismo ocurría con cámara/micrófono cuando el
prompt incluía tipos no gestionados.

Ahora la decisión vive en `src/permission_policy.h` (`Decide`), una función pura
sin CEF:

1. Sin tipos gestionados → `Delegate` (CEF decide).
2. **Cualquier tipo gestionado en BLOCK → `Deny`**, aunque el prompt mezcle
   tipos que NORT no almacena.
3. Tipos no gestionados mezclados y nada bloqueado → `Delegate`, porque aceptar
   aquí concedería también lo que NORT nunca preguntó.
4. Todos los gestionados en Allow → `Allow`.
5. En cualquier otro caso → `Ask` (un solo diálogo, se guarda para cada tipo).

Valores de almacenamiento fuera de 0..2 se leen como Ask: un valor que este
build no entiende nunca se convierte en una concesión implícita. El handler de
medios usa la misma función y sigue cancelando si cámara o micrófono están en
Block; `Continue` debe llevar la máscara completa que exige CEF.

Regresión cubierta en `tests/permission_policy_test.cpp` (`permission_policy`
en CTest): bloqueo + tipo no gestionado, bloqueo + otro permiso gestionado,
cámara/micrófono bloqueados en el prompt, todo permitido, ASK mixto, valores
desconocidos y petición solo de pantalla.

## Correcciones recuperadas de `mission-051/unity-final` (Codex)

La rama remota diverge de este HEAD en `bbe81b1`. Se aplicaron solo los cambios
compatibles y verificables, no la rama completa:

- `9a4d409` — `native_shell.cpp` devoraba `WM_WINDOWPOSCHANGED`, así que
  `DefWindowProc` no sintetizaba `WM_SIZE`/`WM_MOVE` y los controles hijos y CEF
  conservaban el tamaño anterior al maximizar. Ahora se actualiza el velo y se
  deja seguir el mensaje.
- `9a4d409` — `tests/benchmark_tree.py` prioriza la ventana `NortCefPrototype`
  sobre la sombra Liquid; `tests/sentinel/test_p1_window.py` comprueba que el
  menú sigue el borde derecho al maximizar.
- `74bf754` — `tests/sentinel/sentinel_lib.py`: `argtypes`/`restype` de
  `OpenProcess`, `CreateToolhelp32Snapshot` y `Process32First/NextW`, y
  comparación por imagen en vez de por ruta absoluta; `tests/profile-probe.py`
  usa `ThreadingHTTPServer`; `distribution/package.ps1` resuelve licencias con
  `--filter-platform x86_64-pc-windows-msvc` en lugar de `--offline`.

No se recuperaron los cambios de versión (`0.51.0-...`) ni
`experiments/corex/stability-lab`, que no son correcciones de este candidato.

## Código muerto y auditoría de avisos

La compilación de traducción de las 24 unidades con `-Wall -Wextra` contra CEF
156 encontró tres símbolos propios sin ningún consumidor, retirados aquí:
`ToRect` (`liquid_paint.cpp`), `kItemBase` (`main_menu.cpp`) y el campo privado
`system_backdrop_` de `NativeShell`. También se eliminó un `#include <utility>`
duplicado en `cef_host.cpp`. Los avisos restantes son de las cabeceras de CEF y
`-Wmissing-field-initializers` en structs de Win32 inicializados parcialmente
(comportamiento correcto: el resto se pone a cero).

`cargo clippy --all-targets` sí está disponible y hoy reporta **102 avisos de
estilo** (imports sin usar, variantes nunca construidas, `sort_by`→`sort_by_key`,
`== false`, etc.). La mayoría vive en `policy/src/liquid/`, el sistema de diseño
experimental, y no se tocaron en masa para no cambiar la API de ese módulo sin
revisión visual. Queda como deuda U-207. Los tres avisos de variables sin usar
en `policy/src/liquid/geometry.rs`/`events.rs` son stubs conocidos
(`get_key_state` devuelve 0, `star(_, filled)` ignora el relleno): anotados en
U-207 en vez de cambiar el dibujo sin poder verlo.

## Integrado: bloque UNITY-3

| Cambio | Contenido | Prueba |
|---|---|---|
| Descargas atribuidas (U-206) | Esquema **v8**: `download_records.source` guarda solo el host normalizado del origen que inició la descarga (nunca ruta ni query). El panel de descargas envía `origin` y el trabajador lo valida con la misma función que el historial. El inventario de privacidad cuenta descargas por sitio y el borrado selectivo elimina únicamente los registros atribuidos al host; los archivos descargados y las filas antiguas sin origen se conservan. El historial del panel muestra el host atribuido | policy 63/63; compila Windows |
| Zoom global (U-105) | `NativeShell::PostShortcut` resuelve `Ctrl +`, `Ctrl -` y `Ctrl 0` con `PageShortcut` antes que el contenido, y los reenvía a `BrowserHost::ZoomIn/Out/Reset` (zoom persistido por host ya existente). Find, Print y Save siguen siendo del documento | `page_commands` con `-Werror`; compila Windows |
| Altura mínima del panel (U-202) | `menu::Measure` no permite que el límite recorte cabecera y pie: la altura mínima es su suma, así la banda de contenido nunca se invierte y las filas siguen alcanzables por scroll | `menu_layout` con `-Werror` (caso degenerado actualizado) |
| Sesión completa (U-104) | El instantánea de sesión guarda ahora fijadas por pestaña, grupos (id, nombre, color, plegado), asignación pestaña→grupo y los espacios guardados con sus pestañas. Al restaurar se reconstruye el registro de grupos conservando ids y numeración, y se reaplican fijadas, asignaciones y espacios antes de publicar el gestor. Valores fuera del esquema se rechazan y nunca sustituyen la instantánea anterior. Borrar un grupo limpia también las semillas de pestañas cerradas y de espacios, y ninguna semilla puede revivir un id inexistente | policy 63/63; `tab_manager` con `-Werror` (restauración, rechazos y grupos borrados); compila Windows |
| Mantenimiento automático (U-106) | Nueva operación FFI 32: el trabajador de almacenamiento poda a las 50.000 visitas más recientes y compacta si hay más de 64 MiB, como máximo una vez por semana (tabla `maintenance_state`, esquema v9). Se dispara una vez tras restaurar la sesión, fuera del hilo de UI, así que no alarga el arranque visible. Un reloj que retrocede vuelve a ejecutar en vez de saltarse la semana | policy 62/62; `ffi_operations` 32/32; compila Windows |
| Extensiones persistentes (U-204, parcial) | CEF 156 ya no expone `CefExtensionHandler`, así que la única vía real sigue siendo `--load-extension` al arrancar. Ahora las carpetas se guardan en el perfil (`extensions.txt`, una ruta absoluta por línea) y se leen **antes** de `CefInitialize`, que es el único momento en que Chromium acepta el switch. El menú lab permite añadir con el selector de carpetas y quitar con confirmación; el cambio se aplica al reiniciar y no borra archivos. La validación compartida rechaza rutas relativas, duplicados (sin distinguir mayúsculas), comas (separador del switch), controles y listas mayores de 8; el archivo se escribe de forma atómica y nunca se escribe algo que luego no se pueda leer | `extension_folders` con `-Werror` (20 comprobaciones, incluida persistencia real en temporal); compila Windows; CI Linux añadido |
| Espacios en el menú (U-104) | El menú lista los 8 espacios guardados (antes solo 3) y ofrece **Restaurar espacio borrado**, que consume la lista acotada de espacios eliminados; el menú aparece aunque no queden espacios activos si hay uno recuperable. Guardar o restaurar vuelve a escribir la instantánea de sesión | compila Windows; `tab_manager` con `-Werror` |
| Grupos plegables (U-103) | La tira usaba índices de `TabCtrl`, así que ocultar filas habría cambiado la pestaña que se cierra o selecciona. Ahora `NativeShell` entrega el **id** de la pestaña desde `TCIF_PARAM` (`CloseTab`, `SelectTab`, `ShowTabMenu`) y renombrar usa el id, no la posición. `TabManager::VisibleTabs` decide qué filas existen: un grupo plegado oculta sus pestañas pero conserva la activa, y borrar el grupo las libera. El menú contextual de la pestaña ofrece Plegar/Desplegar y Borrar grupo (las pestañas nunca se cierran), y cada pestaña agrupada pinta un raíl con el color del grupo | `tab_manager` con `-Werror` (4 casos nuevos de visibilidad); compila Windows |
| Renombrar grupos (U-103) | Diálogo de texto compartido (`IDD_TEXT_PROMPT`, tema Slate, validación en línea) y entrada **Renombrar grupo…** en el menú contextual de la pestaña. Al revisar el límite apareció un defecto real: `RestoreGroups`/`RestoreWorkspaces` rechazan nombres de más de 80 caracteres o con controles, pero crear o renombrar no los acotaba, así que un nombre largo guardado hacía que el **registro completo** se descartara al reiniciar. Ahora `TabManager::ValidName` acota y limpia en creación, renombrado, guardado de espacios y restauración, y un título de pestaña inservible cae a `Group N` | `tab_manager` con `-Werror` (5 casos nuevos); compila Windows; la plantilla `.rc` no se compiló aquí (sin `rc.exe`) |
| Clave de sitio unificada | El policy guarda cada sitio con el host en minúsculas, sin puntos finales y sin corchetes IPv6 (`privacy::host_of`), pero el shell buscaba permisos y exclusiones de Feather con el host crudo de CEF. Una decisión guardada para `example.com` no se aplicaba a `https://example.com.`, y `[::1]` tampoco coincidía. Ahora `NormalizedHostKey` replica exactamente la regla de Rust (solo ASCII, como `to_ascii_lowercase`) y se usa en el origen del prompt, en el host activo del panel y en las exclusiones de Feather | `host_key` con `-Werror` (12 casos, incluidos IP literal y locale); `permission_policy` 25; compila Windows |
| Contratos en CI | `leviathan.yml` ejecuta ahora `permission_policy` (la regresión P0 del prompt mixto), `extension_folders`, `ffi_operations` y `privacy_panel_contract`; `rust.yml` también se dispara en `mission-**`, así que la suite Rust raíz deja de depender solo de `windows.yml` | YAML válido; los cuatro contratos ejecutados localmente |
| Limpieza de avisos (U-207, parcial) | Retirados avisos reales fuera de `liquid/`: import sin usar y `map(|n| n)`/`== false` en `maintenance.rs`, comparación de longitud en `recovery.rs`, y accesores `as_str()` para `ProfileId`/`CanonicalOrigin` (el valor validado ya es legible). Los avisos de `policy/src/liquid/` siguen pendientes de revisión visual | `cargo clippy` sin avisos en esos archivos |

## Compilación Windows sin MSVC (Zig 0.17.1 + cabeceras CEF 156)

Sin `sudo` no hay MinGW del sistema, pero Zig trae cabeceras MinGW-w64 y el
archivo CEF fijado por `build.ps1` es público. Con eso **sí se compiló** cada
unidad de `src/*.cpp` para `x86_64-windows-gnu` contra las cabeceras CEF 156
reales (`-c`, no enlace): las **24** unidades compilan sin errores, incluidas
`privacy_panel.cpp`, `cef_host.cpp`, `find_bar.cpp`, `main_menu.cpp`,
`browser_data.cpp`, `feather_engine.cpp`, `extension_folders.cpp` y
`text_prompt.cpp`. Los archivos `.rc` **no** se compilan en este host: no hay
`rc.exe`/windres, así que una plantilla nueva solo se valida en Windows.

Esa comprobación encontró un error real introducido en este bloque: el ternario
de `RequestZoom` mezclaba `std::wstring` con `std::string`. Corregido. No
sustituye a MSVC/`ctest` ni prueba comportamiento: es una comprobación de
compilación de traducción, no de enlace ni de ejecución.

## Verificación ejecutada en este host (Linux)

- `cargo fmt --check` y `cargo check --locked --examples` (policy): OK.
- `cargo test --locked` (policy): **63/63** (origen de descarga solo-host, metadatos de sesión y mantenimiento automático).
- `cargo test --locked` (raíz): **29/29**.
- `tab_manager`, `menu_layout`, `page_commands`, `extension_folders`, `host_key`,
  `permission_policy`: OK con `-Werror` (32 casos en `tab_manager`, 25 en permisos,
  20 en carpetas, 12 en la clave de sitio).
- `home_settings`, `no_sidebar`, `home_csp`: OK.
- `ffi_operations_test.py`: 32 operaciones C++/Rust idénticas.
- `permission_policy_test.cpp`: **25 casos**, incluida la regresión del prompt mixto con un permiso bloqueado.
- `privacy_panel_contract_test.py`: ids, recurso y operaciones coherentes.
- **Compilación Windows de traducción**: las 21 unidades de `src/*.cpp`
  compilan para `x86_64-windows-gnu` contra CEF 156 real (Zig 0.17.1).
- **Sin probar en ejecución**: el selector de carpetas, el guardado real en un
  perfil vivo y que Chromium cargue la extensión solo se pueden ver en Windows.
- **Sin MSVC, sin enlace, sin ejecución.** No hay `sudo` para instalar MinGW
  nativo ni SDK/MSVC; `build.ps1`, `ctest` y Sentinel no se ejecutaron. Los
  workflows `cef-prototype.yml`, `windows.yml` y `leviathan.yml` se disparan con
  el push a `mission-050`, pero **no se observaron**: no hay token de GitHub en
  este entorno. La compilación de traducción no sustituye a MSVC/CTest/smoke.

## UNITY Quality Gate

**NO SUPERADO.** Faltan:

1. Compilación Windows del candidato (`build.ps1`), CTest y smoke de CI.
2. Sentinel P0/P1 sobre este candidato.
3. Revisión visual del panel de privacidad, del menú y de Home en Windows, y de
   lo nuevo de este bloque: raíl de grupo en la tira, plegado/borrado/renombrado
   de grupos, diálogo de texto, filas de extensiones en el menú y Restaurar
   espacio borrado. Nada de eso se ha visto funcionar, y las plantillas `.rc`
   nuevas (`prompt.rc`) no se compilaron aquí.

El candidato sigue siendo una base de integración, no una estable.

## Clasificación global

- **INTEGRADO y PROBADO (Rust/Linux):** storage, privacy, recovery,
  maintenance, zoom por host, Feather backend, TabManager, Home como contenido.
- **INTEGRADO sin compilar:** panel de privacidad, zoom en el shell, fila 41 del
  menú, GameSense/EcoQoS, CSP de Home.
- **EXPERIMENTAL:** CORE-X tools, extensiones, Connected lab.
- **NO PUBLICADO:** NORT Shield (ramas de Spectre ausentes).
- **BLOQUEADO:** build/CTest Windows, Sentinel, CI observada, paquete propio con
  SHA256 y acceso directo.
