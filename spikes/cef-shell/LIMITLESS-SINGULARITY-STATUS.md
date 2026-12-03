# PROJECT LIMITLESS SINGULARITY — estado

Rama `mission-067/limitless-singularity`, publicada en
`ahgrxx-ship-it/nova-browser`. Base: `c41e545` (fin de PROJECT LIMITLESS, que a
su vez contiene UNITY, LEVIATHAN y HORIZON). `main` intacto; sin force push.

## 1. Recuperación (BLOQUE 01)

Todo lo anterior está en el historial de esta rama, no solo documentado:

| Misión | Qué aportó | Dónde vive |
|---|---|---|
| HORIZON | Home, Command Center, Library y flujo de productividad | `resources/home.js`, `library_panel.cpp`, `cef_host.cpp` |
| LEVIATHAN | worker Rust, scheduler, recovery, mantenimiento SQLite | `policy/src/{storage_ffi,scheduler,recovery,maintenance}.rs` |
| UNITY | grupos/espacios, renombrado, extensiones persistentes, `host_key` | `tab_manager.*`, `extension_folders.*`, `host_key.h` |
| LIMITLESS | host indexado (esquema v10), `clear_site` transaccional, inventario agrupado | `policy/src/{privacy,storage,migration}.rs` |

Comprobado en esta rama, no supuesto: los 32 comandos FFI
(`tests/ffi_operations_test.py`), el contrato del panel de privacidad, y que
todos los `src/*.cpp` están enlazados en `CMakeLists.txt` (ningún archivo
huérfano).

Integrado de verdad: todo lo anterior. Pendiente de producto (no de código):
pantalla de recuperación y de mantenimiento; NORT Shield sigue imposible porque
las ramas de Spectre no existen en el remoto.

## 2. Auditoría (BLOQUE 02–04)

Se auditó el código real y se descartó lo que ya estaba bien antes de tocar
nada. Resultado por subsistema, con la evidencia:

| Subsistema | Hallazgo | Acción |
|---|---|---|
| Pestañas (CEF) | Se probó `WasHidden` en pestañas ocultas. El SDK lo documenta como «only used when window rendering is disabled» y NORT usa `SetAsChild` (windowed): la llamada era inerte. | **Retirado** (`3b1f954`): la visibilidad windowed depende de la ventana nativa y del rastreador de oclusión de Chromium, que ya está activo por defecto. Sin afirmación de ahorro |
| Almacenamiento | Inventario y borrado selectivo recorrían y parseaban todas las filas. | Ya corregido en LIMITLESS (medido abajo) |
| Sugerencias | Una `UNION` de 768 filas, ordenada entera, para devolver 8. | **Corregido**: dos barridos acotados con corte temprano |
| Feather / GameSense | Único observador; solo calcula cuando el panel está visible (temporizador de 5 s). | Sin cambio: no hay coste permanente |
| Home | Sin `setInterval`, sin `requestAnimationFrame`, sin sondeo. | Sin cambio: no había desperdicio |
| Worker Rust | Consumidor único, colas acotadas, sin sondeo (avisa por `PostMessageW`). | Sin cambio |
| Recuperación | `quick_check` en cada arranque. Medido: 37–46 ms con 100.000 visitas. | Se conserva: es la garantía de integridad, no un desperdicio |
| Privacidad | La caché de permisos del arranque se corta en 2.048 filas por recencia: un BLOCK antiguo caía fuera y el sitio volvía a preguntar. | **Corregido**: los BLOCK van primero en la ventana (test con 40 bloqueos antiguos y 3.000 filas recientes); coste 7,16 → 11,05 ms por arranque |
| Código muerto | 24 unidades C++, todas referenciadas por CMake; sin archivos huérfanos. | Nada que borrar con prueba |
| `policy/src/liquid/` | ~95 avisos de clippy (imports y variantes sin usar, tres stubs). | Documentado, no borrado: el dibujo necesita revisión visual |

## 3. Cambios de esta misión

1. `perf(storage)`: sugerencias sin ordenar la ventana completa — **1,13 ms →
   0,155 ms** por consulta (fixture 768 filas).
2. ~~`perf(tabs)`: `WasHidden` al cambiar de pestaña y al minimizar.~~
   **Retirado** en `3b1f954`: es API de windowless rendering; en windowed no
   hace nada. No se afirma ningún ahorro.
3. `test(bench)`: `tests/bench/windows_cpu.ps1`, medición reproducible del árbol
   de procesos (padre + renderers) con ETW/WPR opcional.
4. `perf(sessions)`: `SaveSession` comparaba solo después de construir todos los
   `CefValue` y el JSON completo. Ahora compara el estado vivo con la forma
   compacta del último snapshot enviado (2.048 campos, sin asignar memoria) y
   solo serializa si algo persistido cambió; la forma se refresca únicamente
   cuando el envío se acepta o el payload confirma igualdad, así que un fallo
   de envío se reintenta. Equivalencia cubierta por `session_shape_test`
   (título, URL, pin, grupo, plegado, renombrado, activa, alta, baja, espacio).
5. `test(storage)`: equivalencia exacta de la reescritura de sugerencias contra
   la consulta anterior, término a término, con duplicados entre favoritos e
   historial y URLs no web.
6. `perf(storage)`: coalescer de avisos del worker. Cada respuesta llamaba a
   `notify` y el shell publicaba un `WM_APP` por respuesta, aunque
   `CefHost::StorageReply` drena toda la cola en un solo mensaje. Ahora un flag
   en el worker agrupa la ráfaga y el consumidor lo limpia antes de su última
   comprobación de vacío; medido con la misma carga: **128 avisos para 128
   respuestas antes, 1 después**. Sin cambios en cola acotada, owner thread,
   handles obsoletos, callback reentrante, cierre con cola llena ni ABI (32 ops).
7. Tests de coste: sugerencias, reapertura de un perfil de 100.000 visitas,
   búsqueda rara en historial y caché de permisos.

## 4. Verificación ejecutada aquí

- `cargo fmt --check` + `cargo test --locked`: **70/70**.
- `tests/ffi_operations_test.py`: 32/32. `privacy_panel_contract_test.py`: OK.
- Barrido de traducción Windows (Zig + cabeceras CEF 156): **24/24 unidades**,
  0 fallos, con el estado de sesión nuevo.
- C++: `session_shape_test` y `tab_manager_test` compilados con
  `-Wall -Wextra -Werror` y en verde; la comparación de 64 pestañas cuesta
  **1,68 µs** (200.000 rondas, `-O2`).

## 5. Lo que no se pudo hacer (y por qué)

- **No hay medición del navegador completo**: este entorno es Linux sin MSVC,
  sin SDK de Windows, sin `rc.exe` y sin CEF enlazable. El 30,1 % de YouTube no
  se puede reproducir ni atribuir aquí.
- Sin token de GitHub no se observa CI.
- La caché de permisos sigue truncada en 2048 filas (medido: 2048 de 5000 en
  7,16 ms). La corrección correcta (consultar por host al preguntar, aplazando
  el callback) está diseñada pero **no se envía sin probarla en Windows**:
  romper los avisos de permiso es peor que el defecto.
- NORT Shield: sin ramas de Spectre en el remoto.
