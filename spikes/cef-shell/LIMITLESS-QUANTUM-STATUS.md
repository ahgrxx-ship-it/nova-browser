# LIMITLESS QUANTUM — trabajo incremental en la UI y su ruta a Chromium

Base: `mission-075/final-strike-integration` (`82fbad6`), fusionada con
LIMITLESS OMEGA. Rama: `mission-081/limitless-quantum` (propuesta; `mission-075`
intacta). Nada de esto se ejecutó en Windows: lo verificado es Rust, contratos de
proceso, pruebas C++ sin Win32 y compilación cruzada.

## Cambios publicados

| Commit | Qué elimina |
|---|---|
| `3e2dff9` | `Layout()` vuelve a colocar todos los controles y redimensiona el navegador aunque nada haya cambiado; `CefHost::Resize` redimensionaba **todos** los contenedores y sus hijos Chromium en cada refresco, incluso con la misma geometría |
| `5d90ba1` | escenario `tabs` en el arnés de CPU de Windows: ocho páginas ligeras rotando con Ctrl+Tab para medir el coste por cambio de pestaña entre compilaciones |
| `175fc74` | el popup de sugerencias se reposicionaba con `SetWindowPos` en cada tecla aunque su rectángulo fuera el mismo |
| `a6053e4` | medición de la búsqueda en biblioteca sobre 200.000 visitas (173 ms con término ausente) y sus dos arreglos posibles, documentados sin tocar el contrato |
| `11d6fab` | la reconstrucción completa de la tira repintaba en cada borrado/inserción; ahora suspende el pintado y repinta una vez |
| `(iconos)` | un icono nuevo repintaba toda la tira; ahora invalida solo la fila de esa pestaña |

`Layout(force)` guarda la firma de lo que le afecta (rectángulo de contenido,
número de pestañas, DPI, transporte) y regresa cuando es idéntica; la primera
colocación, el cambio a pantalla completa y el cambio de DPI pasan `force`.
`Resize` guarda por contenedor la geometría aplicada, de modo que un cambio de
pestaña ya no envía un cambio de viewport a cada renderer abierto.

## Auditoría de "reconstrucción completa ante cambio pequeño"

| Componente | Estado | Acción |
|---|---|---|
| Barra de pestañas | reconstruía ítems + relayout ante un renombrado | parcheo incremental (OMEGA) + `Layout` con firma |
| Barra de navegación / `Layout` | movía ~10 ventanas y redimensionaba el navegador por evento | firma + `force` explícito |
| Contenedores de pestaña (`CefHost::Resize`) | `MoveWindow` de contenedor e hijo Chromium para todas las pestañas | geometría por entrada |
| Omnibox: texto | `SetWindowText` por evento (perdía selección y scroll) | compara antes (OMEGA) |
| Omnibox: sugerencias | `SetWindowPos` por tecla | solo si cambia la geometría |
| Título de ventana | `SetWindowText` por evento | compara antes (OMEGA) |
| Botones atrás/adelante | `EnableWindow` por evento | compara antes (OMEGA) |
| Fila seleccionada | `TabCtrl_SetCurSel` + repintado por evento | compara antes (OMEGA) |
| Hover de pestañas | ya comparaba índice y zona de cierre | sin cambios |
| Descargas | refresco ya limitado a 200 ms y solo con el panel visible | sin cambios |
| Paneles (biblioteca, privacidad, Feather) | consultan al abrirse, no en cada respuesta; las respuestas van por serial | sin cambios |
| Favoritos | consulta solo si cambia la URL activa | sin cambios |
| Estado de sesión | comparación de forma antes de serializar | sin cambios |
| Telegramas del worker | avisos agrupados con bandera atómica | sin cambios |

Duplicación de autoridades: `TabManager` sigue siendo el modelo; `NativeShell` y
`FeatherEngine` guardan solo lo que muestran y se sincronizan con comparación.
La caché de zoom sigue siendo de lectura sobre `zoom_levels`.

## Medidas

| Medida | Valor (perfil de pruebas) |
|---|---|
| `Layout` con firma idéntica | retorno sin `MoveWindow`; comparación de un `RECT` y tres enteros |
| Cambio de pestaña sin cambio de tamaño | cero `MoveWindow` de contenedores y cero `WasResized` a cada renderer |
| `zoom_cache` | 0,100 µs por consulta |
| Forma de sesión (64 pestañas) | 1,915 µs por comparación |
| Página de historial de extremo a extremo | 277 µs, 1 aviso por petición |

Trabajo eliminado por evento, no medible aquí: hasta 2×(nº de pestañas)
`MoveWindow` y otros tantos cambios de viewport en renderers; ~10 `MoveWindow` de
la barra por relayout redundante; cuatro `SetWindowText`/`EnableWindow`/repintados
redundantes; y un `SetWindowPos` por tecla en el popup.

## Hallazgo abierto: búsqueda en biblioteca sobre historial grande

Medido: una búsqueda cuyo término no aparece recorre todo el historial. Con
200.000 visitas cuesta **173 ms** en el worker (término frecuente: 0,35 ms). La
búsqueda se lanza con el botón/Enter, no por tecla, así que no es CPU sostenida,
pero sí una espera perceptible en perfiles grandes.

Probado y descartado por no aportar: pre-lowerar el término en Rust para quitar
un `lower()` por fila (156–187 ms, dentro del ruido). Un arreglo real necesita o
bien un índice de texto (FTS5: esquema nuevo, migración y cambio de semántica de
búsqueda) o bien una ventana de candidatos acotada (dejaría de encontrar filas
antiguas). Ambas cosas cambian contrato o resultados y deben coordinarse con
Fortress/Agente 4 antes de implementarlas; queda la medición como línea base.

## Evaluado y descartado

- **Agrupar escrituras de sesión en el worker**: ahorraría fsyncs en ráfagas de
  título/dirección, pero descartar un guardado aceptado por otro más nuevo puede
  perder el estado que ese envío representaba si la escritura final falla. No se
  implementa.
- **Debounce de `SetStatus`/`SetAddress` con temporizador**: introduce latencia
  visible y no elimina trabajo, solo lo desplaza.
- **Rastrear el contenedor visible para evitar el bucle de `ShowWindow`**: el
  bucle ya solo actúa cuando hay discrepancia; el ahorro no paga el riesgo de una
  visibilidad obsoleta si otra ruta muestra u oculta un contenedor.

## Integración para el Agente 4

Orden sobre `82fbad6` (o el tip vigente):

1. Lo de OMEGA (`4fb22fe` zoom, `582f425` reentrada/multi-worker, `8fe951c`
   sesión directa, `666e3cc` apertura de perfil, `38710fe` tira incremental,
   `8b0f0be` ida y vuelta de historial, `3bacc78`/`3e2dff9`/`175fc74` de esta
   misión).
2. Conflictos esperados: solo `CMakeLists.txt` (bloques CTest) y
   `policy/src/storage.rs` (bloques de pruebas). `native_shell.cpp` y
   `cef_host.cpp` fusionan sin conflicto contra `82fbad6`.

## Verificación reproducible en Windows

```
cargo fmt --check && cargo test --locked          # 86/86
python3 tests/ffi_operations_test.py .            # 32/32
python3 tests/privacy_panel_contract_test.py .    # ok
ctest -R "session_shape|session_shape_regression|zoom_cache|tab_strip_plan|host_key|menu_layout"
.\tests\bench\windows_cpu.ps1 -Scenario tabs -Seconds 60   # nueva
.\tests\bench\windows_cpu.ps1 -Scenario idle -Seconds 120
```

Comprobaciones manuales que faltan y que el arnés `tabs` acompaña: escribir en la
dirección mientras carga una página, cambiar de pestaña con la misma URL, alternar
pestañas con títulos distintos, minimizar/restaurar, cambiar de DPI, y fijar zoom
en un host, navegar fuera y volver.
