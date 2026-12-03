# LIMITLESS — estado

Rama: `mission-062/project-limitless`, creada desde `mission-050/project-unity`
(`518af0b`). No se modificó `main` ni ramas de otros agentes. Cambios locales
ajenos (Sync: `.gitignore`, `src/config.rs`, `src/main.rs`, `.env.example`,
`artifacts/`, `tools/extraorbital/`) siguen sin commit y no se incluyen.

## Fase A — auditoría (ejecutada, no solo redactada)

Inspeccionado el código real de `policy/src/*.rs` (4.981 líneas) y las rutas que
lo consumen (`storage_ffi.rs`, `privacy_panel.cpp`, `cef_host.cpp`). Hallazgos
priorizados, con la solución aplicada en esta rama:

| # | Hallazgo | Evidencia | Estado |
|---|---|---|---|
| A1 | `privacy::clear_site` hacía **un `DELETE` autocommit por fila**. Con `synchronous=FULL` cada uno fuerza su propio fsync: borrar un sitio con 200 visitas costaba ~200 escrituras durables, y además copiaba en memoria la URL de **todas** las filas del perfil. | `privacy.rs` previo: `SELECT id,url FROM {table}` + `for … db.execute(delete)` | **Corregido**: siembra SQL acotada + una sola transacción |
| A2 | El inventario de privacidad parseaba **una URL por fila almacenada** en cada apertura del panel (historial completo + favoritos). | `inventory()` previo: `SELECT url FROM visits` + `host_of` por fila | **Corregido**: host almacenado e indexado (esquema v10) + `GROUP BY host` |
| A3 | El mapa del inventario clonaba el host en cada fila nueva (`entry(host.clone())`). | `inventory()` previo | **Corregido**: contadores por host y el `String` se mueve una sola vez |
| A4 | El host de cada visita/favorito no se guardaba, así que cualquier consulta por sitio tenía que re-parsear URLs. | esquema v9 | **Corregido**: columnas `host` + índices (v10), con backfill único en la migración |
| A5 | `migrate_hosts` debe tolerar perfiles mínimos sin `visits` o sin `bookmarks`. | dos tests de esquema v2 fallaron al implementarlo | **Corregido**: comprueba `sqlite_master` antes de alterar e indexar |
| A6 | El import de favoritos insertaba sin host, dejando filas invisibles al inventario. | `migration::apply` | **Corregido**: calcula el host en la misma inserción |
| A7 | La caché de permisos del arranque se corta en 2048 filas: con 5.000 sitios guardados solo se cargan 2.048, así que un BLOCK antiguo no se aplica y el sitio vuelve a preguntar. | tests `loading_the_permission_cache_is_cheap_at_scale` (`2048 of 5000 kept`) y `cached_permissions_keep_old_blocks_inside_the_window` | **Mitigado**: los BLOCK ocupan la ventana primero (coste 7,16 → 11,05 ms por arranque). El caso de más de 2.048 bloques sigue en L-10, porque necesita aplazar callbacks de CEF y validarse en Windows |

Descartado tras revisar (no era desperdicio): `suggest` ya limita candidatos
(256 favoritos / 512 visitas) y usa `prepare_cached`; `list` ya pagina por
keyset; `Store::open` ya cachea statements, usa WAL y hace `quick_check`; el
`scheduler` ya es un consumidor único con colas acotadas y fairness ponderada;
`maintenance::auto` cuesta una consulta por arranque (corre como máximo semanal).

## Medición real (este host Linux, `cargo test -- --nocapture`)

Test `privacy::tests::inventory_and_clear_scale_to_a_busy_profile`: 20.000
visitas repartidas en 2 hosts.

| Ruta | Antes | Después | Ganancia |
|---|---|---|---|
| Inventario del panel (20k filas) | 112,7 ms | **2,26 ms** | ~50× |
| Borrado selectivo (10k filas) | 80,3 ms | **17,2 ms** | ~4,7× (queda 1 fsync en vez de 10.000) |

Antes se midió la misma ruta con la implementación previa del repositorio, en
el mismo host y con el mismo fixture. Detalle y metodología en
`LIMITLESS-BENCHMARKS.md`.

## Esquema y contrato

- SQLite: **v10** (`visits.host`, `bookmarks.host`, `idx_visits_host`,
  `idx_bookmarks_host`). La migración rellena el host de las filas existentes;
  una URL que este build no acepta queda con `host=''` y sigue sin atribuir.
- FFI: **sin cambios**, 32 operaciones (`ffi_operations_test.py` en verde). El
  único cambio de firma interna es `privacy::clear_site(&mut Connection, …)`;
  el trabajador de almacenamiento ya tenía `&mut Store`.

## Verificación ejecutada

- `cargo fmt --check` (policy): OK.
- `cargo test --locked` (policy): **64/64** (antes 63; +1 test de escala).
- `cargo check --locked --examples`: OK.
- `cargo clippy --all-targets`: sin avisos nuevos en `privacy.rs`,
  `storage.rs` ni `migration.rs` (solo el `ALLOW` semántico ya conocido).
- `ffi_operations_test.py`: 32/32. `privacy_panel_contract_test.py`: OK.
- Serie C++ de UNITY (`tab_manager`, `menu_layout`, `page_commands`,
  `permission_policy`, `extension_folders`, `host_key`) y guardas
  `no_sidebar`/`home_csp`: sin tocar y en verde.

## Bloqueado en este entorno

- Sin MSVC/SDK Windows ni `rc.exe`: no hay compilación enlazada, CTest real,
  Sentinel ni ejecución del navegador. Sin token de GitHub: CI no observable.
- Por tanto **no hay mediciones del navegador completo** (arranque, CPU en
  reposo, memoria privada). Este bloque mide rutas Rust con su fixture real,
  no el navegador.
