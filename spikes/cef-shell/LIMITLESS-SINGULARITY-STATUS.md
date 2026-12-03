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
| Pestañas (CEF) | Al ocultar la pestaña solo se hacía `SW_HIDE` del contenedor; **nunca** se llamaba `WasHidden`. El navegador oculto seguía componiendo y con sus temporizadores. Minimizar la ventana tampoco paraba la página activa. | **Corregido**: `ApplyBrowserVisibility()` + `WindowVisibilityChanged` |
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
2. `perf(tabs)`: `WasHidden` al cambiar de pestaña, al abrir una pestaña en
   segundo plano y al minimizar/ocultar la ventana.
3. `test(bench)`: `tests/bench/windows_cpu.ps1`, medición reproducible del árbol
   de procesos (padre + renderers) con ETW/WPR opcional.
4. Tests de coste: sugerencias, reapertura de un perfil de 100.000 visitas,
   búsqueda rara en historial y caché de permisos.

## 4. Verificación ejecutada aquí

- `cargo fmt --check` + `cargo test --locked`: **67/67**.
- `tests/ffi_operations_test.py`: 32/32. `privacy_panel_contract_test.py`: OK.
- Barrido de traducción Windows (Zig + cabeceras CEF 156): **24/24 unidades**,
  0 fallos, con los cambios de visibilidad incluidos.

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
