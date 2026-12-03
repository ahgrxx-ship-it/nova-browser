# LIMITLESS OMEGA — estado y auditoría transversal

Base: `mission-075/final-strike-integration` (`82fbad6`).
Rama de trabajo: `mission-074/infinity-omega` (propuesta; `mission-075` intacta).
Nada de esto se ha ejecutado en Windows: lo verificado es Rust, contratos de
proceso y compilación cruzada. Las cifras son del perfil de pruebas.

## Fase 1 — recuperación y verificación de lo anterior

| Elemento | Cómo se verificó | Resultado |
|---|---|---|
| Caché de zoom | `tests/zoom_cache_test.cpp` (CTest `zoom_cache`) | acierto por host normalizado, 0,105–0,129 µs |
| Invalidación al cambiar zoom | `PersistZoom` actualiza la caché solo si el envío se acepta; `HandleZoomReply` la refresca con el valor almacenado | sin estados obsoletos en el camino probado |
| Aislamiento entre perfiles | la caché vive en cada `CefHost`; la autoridad sigue siendo `zoom_levels` en SQLite | una caché por ventana/proceso |
| Persistencia | `ZoomGet`/`ZoomSet` siguen siendo las únicas escrituras en `zoom_levels`; la caché es de solo lectura tras la primera respuesta | sin cambios en el esquema ni en la durabilidad |
| Fallo de escritura asíncrona | `data_.Send` falla → no se memoriza el nivel; la siguiente carga vuelve a preguntar | el perfil queda como estaba |
| Equivalencia de serialización | prueba que parsea árbol intermedio y ruta directa y compara documentos | idéntico byte a byte |
| Reentrada | `a_request_from_inside_the_reply_callback_is_served` | aceptada y atendida en el siguiente poll |
| Múltiples workers | `two_workers_keep_their_replies_separate` | seriales 41/42 nunca se cruzan |
| Notificaciones agrupadas | `reply_burst_posts_coalesced_wakeups`, `a_reply_after_a_drain_posts_another_wakeup`, `concurrent_production_and_drain_lose_nothing` | 1 aviso por ráfaga, sin pérdidas |

## Fase 2 y 4 — auditoría de rutas y duplicación

Rutas revisadas: `CefHost` (eventos de navegación, título, carga, descarga,
permisos), `TabManager` (modelo), `NativeShell` (tira de pestañas, barra de
dirección, estado, historial), `FeatherEngine` (lista del panel), `BrowserData`
(cola y avisos), worker Rust (cola con prioridades, respuestas, sesión,
privacidad, zoom), Home (`new_tab.html` + `home.js`).

Encontrado y corregido:

- **Tira de pestañas reconstruida ante cambios mínimos.** `SetTabs` borraba todos
  los ítems, los insertaba de nuevo y llamaba a `Layout()` —que mueve todos los
  controles de la barra y redimensiona el navegador— aunque solo cambiara un
  título. Ahora `tab_strip_plan.h` decide entre reconstruir y parchear: con los
  mismos identificadores solo se reescriben las filas renombradas, sin relayout.
  Un cambio de color de grupo repinta sin mover nada.
- **Llamadas Win32 repetidas por evento.** `SetWindowText` del título de ventana,
  `TabCtrl_SetCurSel` + repintado de la tira, `EnableWindow` de atrás/adelante y
  `SetWindowText` del campo de dirección se ejecutaban en cada refresco aunque el
  valor fuera el mismo (el campo además perdía selección y scroll). Ahora cada
  uno compara antes.
- **Títulos por identificador.** `SetTabTitleFor` recorre la tira y ahora no
  reescribe una fila cuyo título no cambió.

Duplicaciones evaluadas y **no** tocadas, con motivo:

- `TabManager` es el modelo y `NativeShell`/`FeatherEngine` son vistas con su
  propia caché de lo mostrado; la sincronización es unidireccional y ahora
  incremental. No hay dos autoridades del mismo estado.
- `SiteIcons` (tickets de descarga de icono) y `site_icons_` (HICON por pestaña)
  tienen claves iguales pero responsabilidades distintas.
- La caché de zoom en C++ es de lectura a través de la tabla `zoom_levels`; no
  duplica la escritura.
- `privacy::ALLOW` solo lo usan las pruebas: es una constante de política, se
  conserva (silenciar el aviso de clippy no aporta).

Sin código muerto demostrado eliminado en esta pasada.

## Fase 3 y 5 — medidas de esta misión

| Medida | Valor (perfil de pruebas) |
|---|---|
| Página de historial de extremo a extremo (FFI → SQLite → codificación → aviso → poll) | 277 µs, 1 aviso por petición |
| Apertura de perfil con `quick_check`: 6 MB / 25 MB | 23 ms / 110 ms |
| Caché de zoom por consulta | 0,105–0,129 µs |
| Guardado de sesión de 64 pestañas (documento directo vs re-serializado) | 655 µs vs 883 µs |
| `Capture` de forma de sesión con 64 pestañas | 20,4 µs |

Trabajo eliminado por evento de navegación (no medible en este entorno): N
inserciones de pestaña + `TabCtrl_DeleteAllItems` + ~10 `MoveWindow` + resize del
navegador en cada refresco con los mismos identificadores; y hasta cuatro
`SetWindowText`/`EnableWindow`/repintados redundantes por evento.

## Integración para el Agente 4

Orden recomendado sobre `82fbad6` (o el tip que corresponda):

1. `4fb22fe` caché de zoom + CTest `zoom_cache` (C++).
2. `582f425` pruebas de reentrada y múltiples workers (solo Rust).
3. `8fe951c` documento de sesión directo (Rust).
4. `666e3cc` medida de apertura de perfil (solo prueba).
5. `38710fe` tira de pestañas incremental + llamadas Win32 deduplicadas + CTest
   `tab_strip_plan` (C++).
6. `8b0f0be` medida de ida y vuelta de historial (solo prueba).

Conflictos esperados: solo `CMakeLists.txt` (bloques de CTest) y
`policy/src/storage.rs` (bloques de pruebas). `cef_host.cpp` y
`native_shell.cpp` fusionan sin conflicto contra `82fbad6`.

## Comprobaciones

```
cargo fmt --check && cargo test --locked     # 86/86
python3 tests/ffi_operations_test.py .       # 32/32
g++ tests/zoom_cache_test.cpp                # ok
g++ tests/tab_strip_plan_test.cpp            # ok
Zig 24/24 unidades (native_shell y cef_host incluidos)
```

## Verificación pendiente en Windows

- Parcheo de la tira: abrir/cerrar/renombrar pestañas, grupos colapsados y
  reordenaciones (la ruta de reconstrucción sigue siendo la misma).
- Campo de dirección: escribir mientras carga una página (no debe perder
  selección ni cursor), y cambio de pestaña con la misma URL.
- Título de ventana: alternar pestañas con títulos distintos y estado de carga.
- Zoom: fijar un nivel en un host, navegar a otro y volver; comprobar que no
  reaparece el valor antiguo y que un perfil nuevo no hereda niveles.
- Barrido completo de CTest en MSVC y medición con `tests/bench/windows_cpu.ps1`.
