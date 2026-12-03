# LIMITLESS — backlog

Orden por impacto medible y riesgo. «Bloqueado» significa que necesita Windows,
CI observable o código que aún no existe; nunca se marca como hecho sin prueba.

## Hecho en esta rama

| ID | Cambio | Prueba / medida |
|---|---|---|
| L-01 | `clear_site` en una sola transacción, con siembra SQL por host | 80,3 ms → 17,2 ms (10k filas); test de escala |
| L-02 | Host almacenado e indexado en `visits`/`bookmarks` (esquema v10) | `EXPLAIN` implícito en el test; `GROUP BY host` |
| L-03 | Inventario por `GROUP BY host`, sin parsear URLs ni clonar claves | 112,7 ms → 2,26 ms (20k filas) |
| L-04 | Backfill de host tolerante a perfiles sin `visits`/`bookmarks` | dos tests de esquema v2 en verde |
| L-05 | El import de favoritos guarda el host | `migration::tests` en verde |

## Siguiente (Rust, verificable aquí)

| ID | Problema | Evidencia | Paso concreto |
|---|---|---|---|
| L-10 | `PrivacyList` corta la caché en 2048 filas. Un BLOCK fuera de esa ventana no se aplicaba y el sitio volvía a preguntar. | `loading_the_permission_cache_is_cheap_at_scale`, `cached_permissions_keep_old_blocks_inside_the_window` | **Mitigado**: los BLOCK entran primero en la ventana (40 bloqueos antiguos conservados entre 3.000 filas recientes; 11,05 ms por arranque). Queda pendiente resolver por host al preguntar cuando haya más de 2.048 sitios bloqueados: aplazar el callback hasta `PrivacyGet` y cancelarlo al cerrar, con prueba en Windows |
| L-11 | `SaveSession` serializa y escribe la sesión en cada cambio de pestaña activa (el payload cambia solo por el índice activo). | `RefreshActive` → `SaveSession`; `sessions::save` | Comparar payload contra el guardado y omitir escrituras que solo cambian `active`; medir con 50 pestañas |
| L-12 | `recovery::open_or_recover` + `quick_check` en cada arranque sobre perfiles grandes: coste O(páginas). | `Store::open` | Medir con 100 MB de base; si es visible, limitar la comprobación completa a cierres sucios |
| L-13 | `suggest` ordena candidatos y deduplica con `BTreeSet<String>`; el límite ya acota a 512, pero cada URL aceptada se clona. | `storage::suggest` | Deduplicar por hash o reutilizar el `String` del row |
| L-14 | Avisos de `policy/src/liquid/` (~95): imports sin usar y variantes nunca construidas; tres stubs (`get_key_state`, `star(filled)`, grosor de `menu`). | `cargo clippy` | Limpiar imports por módulo; los stubs necesitan revisión visual antes de tocar el dibujo |

## C++ / navegador (necesita Windows para medir)

| ID | Problema | Paso |
|---|---|---|
| L-20 | No hay medición del arranque real ni de CPU en reposo. | `build.ps1`, `ctest`, Sentinel y perfilado ETW/WPR en el host autorizado |
| L-21 | El observador de Feather mantiene un hilo permanente con muestreo periódico. | Verificar intervalos reales y evaluar despertar por evento de presión |
| L-22 | Cada respuesta del trabajador se entrega como JSON y el shell la parsea con `CefParseJSON`. | Medir tamaño de respuestas de historial/sugerencias; considerar un canal binario solo si el perfil lo justifica |
| L-23 | Restauración progresiva y suspensión de pestañas: sin datos de memoria real. | Benchmarks con 20/50 pestañas y 5 páginas ligeras en Windows |

## Bloqueado por plataforma

- NORT Shield: las ramas de Spectre no existen en el remoto; no se simula.
- Extensiones: CEF 156 sin `CefExtensionHandler`; solo `--load-extension` al arrancar (ya persistido).
- CI: sin token de GitHub no se puede observar ni corregir el primer fallo de Actions.
