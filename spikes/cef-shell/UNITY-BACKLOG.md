# UNITY — backlog

## P0

| ID | Problema | Evidencia | Siguiente paso |
|---|---|---|---|
| U-001 | El candidato no se ha compilado ni ejecutado en Windows/CEF. | Sin MSVC/SDK/CEF en Cloud; CI Windows no legible sin token. | `build.ps1` + `ctest` + Sentinel P0 en el host autorizado. |
| U-002 | *(conectado, pendiente de compilar)* Privacy, Recovery y Maintenance ya tienen FFI 21-28 y panel real; falta la compilación Windows. | `dd11f09`, contrato `privacy_panel_contract` en verde. | Compilar en Windows y probar permisos/backup en el host autorizado. |
| U-003 | Cache `known_own` de Phantom indexaba solo PID: uno reutilizado se contaba como propio un tick. | Corregido a `map<pid, creation_time>`; la imagen solo se omite si la creación coincide. | Compilar/verificar en Windows; no se pudo aquí. |

## P1

| ID | Problema | Siguiente paso |
|---|---|---|
| U-101 | Sentinel QA no se ejecutó contra este candidato. | Correr `tests/sentinel/run_all.py` en Windows; adjuntar resultados. |
| U-102 | *(resuelto)* El Command Center consulta historial y favoritos por serial, recarga la lista al llegar la respuesta y limita a 12 por fuente. | Falta probarlo con datos reales en Windows. |
| U-103 | *(resuelto)* La tira migró a identificadores (`TabIdAt`, callbacks por id) y `TabManager::VisibleTabs` decide las filas: plegar oculta el grupo salvo la pestaña activa, borrar el grupo las libera y el menú contextual ofrece plegar/desplegar y borrar. Renombrar ya usa un diálogo de texto validado; falta verlo en Windows y dar el mismo diálogo a renombrar/borrar espacios guardados (hoy solo se abren y se restaura el último borrado). |
| U-104 | *(resuelto)* La instantánea de sesión persiste fijadas, grupos (id/nombre/color/plegado), asignaciones y espacios con sus pestañas; la restauración reconstruye el registro antes de publicar el gestor. | Falta verlo en Windows: cerrar con grupos/espacios y reabrir. |
| U-105 | *(resuelto)* Zoom persistente por host (`bdda850`) y atajos globales `Ctrl +/-/0` resueltos en `NativeShell::PostShortcut` antes del contenido. | Ver el zoom con foco dentro de la página en Windows. |
| U-106 | *(resuelto)* FFI 32 `MaintenanceAuto`: poda a 50.000 visitas y compacta >64 MiB como máximo semanalmente en el trabajador de almacenamiento, tras restaurar la sesión (esquema v9). | Medir en Windows el primer arranque tras una semana con historial grande. |
| U-107 | *(resuelto)* Home renderiza `#rows` con borrado en dos pasos; el test Node cubre la lista vacía persistida, URLs, límites y no mutación. | Ver la pantalla en Windows sigue pendiente. |
| U-108 | *(disparador resuelto)* El workflow Linux cubre `mission-**` (`98a8031`), pero su ejecución no se puede observar sin token. | Abrir Actions en GitHub y corregir el primer fallo real. |

## P2

| ID | Problema |
|---|---|
| U-201 | Fold de búsqueda solo usa locale de Windows; documentar y probar en CI Windows. |
| U-202 | *(resuelto)* `menu_layout::Measure` fija el mínimo en cabecera+pie, así la banda de contenido nunca se invierte. |
| U-203 | FFI de storage: `ApplyImport` conserva preview, pero no hay prueba específica. |
| U-204 | *(parcial)* Extensiones: CEF 156 **eliminó** `CefExtensionHandler`/`LoadExtension`. Las carpetas ya se guardan en el perfil (`extensions.txt`) y se aplican como `--load-extension` en el siguiente arranque; el menú lab permite añadirlas y quitarlas. Falta verlo en Windows con una extensión real y decidir si se admite también una carpeta arrastrada. |
| U-205 | CORE-X (`tools/*`) sin consumidor en el navegador; no eliminar, marcar experimental. |
| U-206 | *(resuelto)* Esquema v8: `download_records.source` guarda el host normalizado; el inventario cuenta descargas y el borrado selectivo elimina solo las filas del host, nunca los archivos. |
| U-207 | *(parcial)* Avisos reales fuera de `liquid/` corregidos (`maintenance`, `recovery`, `credentials`). Quedan ~95 avisos en `policy/src/liquid/` (imports sin usar, variantes nunca construidas) y tres stubs reales: `get_key_state` siempre 0, `star(_, filled)` ignora el relleno y `menu()` define un grosor que no usa. Limpiar por módulo y revisar visualmente los iconos antes de tocar el dibujo. |

## Resuelto en UNITY-2

| ID | Qué quedó hecho |
|---|---|
| U-002 | FFI y panel de privacidad, copia y mantenimiento; además dos defectos de backend (`clear_site` por subcadena y cámara imposible de guardar). |

## P3

| ID | Problema |
|---|---|
| U-301 | No hay paquete/instalador de este candidato ni SHA256 propio. |
| U-302 | Benchmarks de navegador real pendientes (arranque, CPU, memoria, restauración). |
| U-303 | NORT Shield no publicado por Spectre; no simular contadores. |
