# LIMITLESS — integración en PROJECT UNITY

## Qué se entrega

Rama `mission-062/project-limitless`, creada sobre `518af0b`
(`mission-050/project-unity`). Los commits son independientes entre sí y se
pueden incorporar por separado; ninguno toca `main`.

| Commit | Alcance | Depende de |
|---|---|---|
| `privacy`+`storage`+`migration`: host indexado y clear transaccional | policy Rust | nada |
| `docs(limitless)` | documentación de la misión | el anterior |

## Orden de integración

1. **Recompilar `policy`** (`cargo build --locked --release`): el esquema pasa a
   **v10** y hay una migración nueva (`privacy::migrate_hosts`).
2. **No hay cambios de ABI**: las 32 operaciones FFI siguen igual. El shell no
   necesita recompilarse por este bloque, pero sí conviene recompilarlo junto
   con el resto para no mezclar binarios.
3. **Base de datos**: la migración es automática al abrir el perfil. Hace
   `ALTER TABLE` de `visits` y `bookmarks`, crea dos índices y rellena el host
   de las filas existentes dentro de la misma transacción; si algo falla, el
   `open_or_recover` de recovery entra en juego como hasta ahora.
4. **Perfiles antiguos**: un perfil mínimo sin tabla `visits` o `bookmarks` se
   migra sin error (se comprueba `sqlite_master`).
5. **Reversión**: volver a un binario con esquema v9 sobre una base v10 falla
   (v10 > 9 se rechaza por diseño). Para revertir hay que restaurar la copia de
   `recovery` o partir de un perfil nuevo; no hay downgrade automático.

## Qué cambia para otros agentes

- `privacy::clear_site` pasa a `&mut Connection`. Solo lo llama el trabajador de
  almacenamiento, que ya tenía `&mut Store`. Si otro consumidor lo usa, necesita
  acceso mutable.
- `Store::visit`, `Store::toggle` y `migration::apply` escriben ahora la columna
  `host`. Cualquier inserción directa nueva en `visits`/`bookmarks` debe
  rellenarla, o la fila quedará fuera del inventario (`host=''`).
- `privacy::inventory` ya no lee `visits.url`; si se añade otra tabla con URLs,
  hay que decidir explícitamente si debe aparecer en el inventario.

## Verificación mínima tras integrar

```bash
cd spikes/cef-shell/policy
cargo fmt --check && cargo test --locked        # 64/64 en esta rama
cd .. && python3 tests/ffi_operations_test.py .
python3 tests/privacy_panel_contract_test.py .
```

En Windows, además: `build.ps1`, `ctest`, `tests/sentinel/run_all.py` y una
prueba manual del panel de privacidad (inventario, borrado selectivo de un
sitio con historial largo).

## Rutas que no se tocaron

`native_shell`, `cef_host`, `main_menu`, `TabManager`, Home y Feather: intactos
en este bloque para no chocar con Verde. Cualquier parche sobre ellos se
entregará como commit independiente descrito en `LIMITLESS-HANDOFF.md`.
