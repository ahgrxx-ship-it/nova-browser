# UNITY — backlog

## P0

| ID | Problema | Evidencia | Siguiente paso |
|---|---|---|---|
| U-001 | El candidato no se ha compilado ni ejecutado en Windows/CEF. | Sin MSVC/SDK/CEF en Cloud; CI Windows no legible sin token. | `build.ps1` + `ctest` + Sentinel P0 en el host autorizado. |
| U-002 | Privacy Center, Recovery y Maintenance no tienen consumidor C++/UI. | `privacy.rs`, `recovery.rs`, `maintenance.rs` solo expuestos por FFI; `browser_data` no los llama. | Añadir operaciones tipadas y panel; compilar; probar permisos por sitio y backup/restore. |
| U-003 | Cache `known_own` de Phantom indexaba solo PID: uno reutilizado se contaba como propio un tick. | Corregido a `map<pid, creation_time>`; la imagen solo se omite si la creación coincide. | Compilar/verificar en Windows; no se pudo aquí. |

## P1

| ID | Problema | Siguiente paso |
|---|---|---|
| U-101 | Sentinel QA no se ejecutó contra este candidato. | Correr `tests/sentinel/run_all.py` en Windows; adjuntar resultados. |
| U-102 | Command Center no busca historial ni favoritos. | Consulta asíncrona con serial y cancelación; límite de filas. |
| U-103 | Grupos plegables bloqueados por índices de `TabCtrl`. | Migrar la tira a identificadores antes de ocultar filas. |
| U-104 | Espacios/fijadas/grupos no persisten. | Esquema SQLite y migración con pruebas de reapertura. |
| U-105 | Zoom sin persistencia por sitio y sin atajo global con foco en chrome. | Guardar por origen; manejar `PageShortcut` también en `NativeShell::PostShortcut`. |
| U-106 | Maintenance sin programación ni FFI. | Operación `Maintenance` con umbral de freelist y poda acotada; ejecutar al cerrar o cada N días. |
| U-107 | Home: no se pueden borrar accesos existentes. | Renderizar `#rows` con borrado confirmado y test de datos. |
| U-108 | El workflow Linux nuevo no se ha observado en GitHub. | Revisar primera ejecución y corregir si falla. |

## P2

| ID | Problema |
|---|---|
| U-201 | Fold de búsqueda solo usa locale de Windows; documentar y probar en CI Windows. |
| U-202 | `menu_layout::Measure` no fija mínimo cuando max_height < cabecera+pie. |
| U-203 | FFI de storage: `ApplyImport` conserva preview, pero no hay prueba específica. |
| U-204 | Extensiones: solo apertura de chrome://extensions; sin instalación/persistencia MV3. |
| U-205 | CORE-X (`tools/*`) sin consumidor en el navegador; no eliminar, marcar experimental. |

## P3

| ID | Problema |
|---|---|
| U-301 | No hay paquete/instalador de este candidato ni SHA256 propio. |
| U-302 | Benchmarks de navegador real pendientes (arranque, CPU, memoria, restauración). |
| U-303 | NORT Shield no publicado por Spectre; no simular contadores. |
