# LIMITLESS INFINITY — entrega para el integrador (Agente 4)

Estado a esta entrega. Nada de esto se ha ejecutado en Windows: todo lo medido
sale del perfil de pruebas de Rust o de binarios de prueba compilados con g++.
La compilación Zig solo demuestra que el C++ acepta los cambios con las
cabeceras de CEF, no que NORT arranque.

## Ramas y commits

| Rama | Contenido |
|---|---|
| `mission-074/limitless-infinity` | Solo mi trabajo de M0074 sobre `integration/limitless-supremacy` (`2a6c72f`). Es la rama limpia para revisar el delta. |
| `mission-074/infinity-final-strike` | `mission-075/final-strike-integration` (`20cab01`) + el trabajo de esta misión ya fusionado y verificado. **Propuesta**; no he tocado `mission-075`. |
| `integration/limitless-supremacy` | Propuesta anterior (M0070). No la he modificado en esta misión. |

Commits de esta misión, en orden de integración:

1. `4fb22fe` `perf(cef): answer repeated zoom lookups from a bounded host cache`
   — `src/zoom_cache.h` (nuevo), `src/cef_host.cpp`, `tests/zoom_cache_test.cpp`
   (nuevo), `CMakeLists.txt` (CTest `zoom_cache`).
2. `582f425` `test(storage): cover reentrant requests and two concurrent workers`
   — solo `policy/src/storage_ffi.rs`; dos pruebas nuevas, sin cambio de ABI.
3. `8fe951c` `perf(sessions): store the session document the shell already encoded`
   — `policy/src/sessions.rs` (`save_encoded`), `policy/src/storage_ffi.rs`
   (la operación `SaveSession` usa los bytes recibidos).
4. `d24360c` (solo en `infinity-final-strike`) merge de lo anterior sobre
   `20cab01`; el único conflicto fue `CMakeLists.txt` y se conservaron los dos
   CTest (`session_shape_regression` de Phantom y `zoom_cache`).

## Qué ya estaba incluido antes de empezar

`mission-075/final-strike-integration` (`20cab01`) ya contiene:

- LIMITLESS anterior: `2a6c72f` (sugerencias, índice de host, backfill acotado,
  forma de sesión, avisos coalescidos, listas directas, equivalencia de
  sugerencias).
- Phantom `4c5a5de` (baseline CPU controlado, `session_shape_regression_test`,
  CPU-TRACE-01) y `d1d20d4`.
- Fortress `74e68ca` (CONNECTED-CLOSE-01: causa raíz y arreglo de cierre Connected)
  y `c4240b4` (Titan: VP9/AV1).
- CORE-X `79440e5` (captura verificada de YouTube y analizadores de trazas).

No he modificado ninguno de esos commits ni sus ramas.

## Dependencias y orden

- El CTest `zoom_cache` solo necesita `src/zoom_cache.h`; no depende de CEF ni de
  Rust. Si el integrador reordena, debe entrar junto con `cef_host.cpp`.
- `save_encoded` mantiene `save()` como envoltorio, así que las pruebas y
  llamadas existentes siguen compilando; el único consumidor nuevo es la
  operación FFI `SaveSession`.
- Ningún cambio toca firmas C (`nort_storage_*`), el formato de las respuestas ni
  el esquema SQLite (sigue en v10).

## Riesgos

- **Zoom en caché (C++):** el nivel se recuerda tras un `ZoomGet` respondido o un
  `ZoomSet` enviado con éxito. Si el perfil cambia de valor por fuera de esta
  sesión (no ocurre hoy), la primera carga de ese host usaría el valor en
  memoria. Un fallo de escritura deja el nivel visible intacto y el perfil como
  estaba, igual que antes.
- **Sesión con bytes del shell:** se guarda el documento recibido tras validarlo
  con `Session::validate()`. Un payload con campos desconocidos se conservaría
  tal cual en la base; `load` los ignora. Si el integrador prefiere el documento
  normalizado, basta con volver a llamar `save()`.
- **C++ sin ejecutar:** el arreglo de zoom y el merge de `cef_host.cpp` necesitan
  la compilación y la pasada real en Windows.

## Pruebas ejecutadas en el árbol fusionado

```
cd spikes/cef-shell/policy && cargo fmt --check && cargo test --locked   # 84/84
cd .. && python3 tests/ffi_operations_test.py .                          # 32/32
python3 tests/privacy_panel_contract_test.py .                           # ok
g++ ... tests/zoom_cache_test.cpp           # 0,105–0,129 µs por consulta
g++ ... tests/session_shape_regression_test.cpp src/tab_manager.cpp
                                            # Capture 20,4 µs (64 pestañas)
Zig 24/24 unidades de src/*.cpp (incluye cef_host.cpp con la caché de zoom)
```

## Mediciones de esta misión (perfil de pruebas, no Release)

| Cambio | Antes | Después |
|---|---|---|
| Zoom por navegación a un host ya visto | consulta SQLite + codificación + aviso al hilo UI | 0,105 µs en memoria |
| Guardado de sesión de 64 pestañas | serialización extra del documento + escritura | escritura directa; 655 µs frente a 883 µs por guardado en la prueba |
| Apertura de perfil (incluye `quick_check`) | no medido | 23 ms con 50.000 visitas (6 MB); 110 ms con 200.000 (25 MB) |

La apertura del almacén es el coste de arranque medido más alto que queda. Es una
puerta de integridad deliberada (perfil dañado se rechaza en vez de servir filas
corruptas) y corre en el worker, no en el hilo de UI; no propongo quitarla sin
una alternativa que conserve esa garantía.

No son rendimiento global del navegador: son costes del worker y de la ruta C++
que se repiten por navegación o por cambio de sesión.

## Cambios descartados (y por qué)

- **Comparar el payload antes de escribir** (`SELECT payload` + saltar la
  transacción): la lectura de un documento de ~100 KB cuesta más que la
  transacción que ahorra en el caso normal (cambio real), y el shell ya evita
  enviar bytes idénticos. Se conserva la guarda SQL existente.
- **Política de VACUUM nueva:** el umbral actual (más de 25 % de páginas libres o
  más de 64 MiB) ya evita compactaciones sin retorno; no encontré una política
  mejor que no comprometa el control de espacio. Sin cambios.
- **Debounce de `SaveSession` en el worker:** retrasaría persistencia real y el
  shell ya filtra por forma; el riesgo de perder estado supera la ganancia.
- **`#[allow(dead_code)]` sobre `privacy::ALLOW`:** es una constante de política
  usada por las pruebas; silenciar el aviso no aporta nada.

## Notas de coordinación

- `mission-075/final-strike-integration` sigue intacta; esta propuesta vive en
  `mission-074/infinity-final-strike`.
- `mission-067/limitless-singularity` quedó apuntando al árbol ya fusionado por
  un push anterior; el delta limpio está en `mission-067/limitless-only`.
- Los artefactos de traza de CORE-X/Phantom añaden ~2,79 M de líneas al diff de
  `final-strike` (`artifacts/.../watch-*.json`); el código es una fracción. Si
  molestan para la revisión, se pueden excluir sin tocar el código.
