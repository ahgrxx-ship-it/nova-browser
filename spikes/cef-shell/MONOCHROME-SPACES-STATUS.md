# M0086 — MONOCHROME SPACES

Remodelación visual de las superficies internas de NORT. Rama
`mission-086/monochrome-spaces`, basada en `main` (`a85b8ac`) con todo el trabajo
CPU de `mission-081/limitless-quantum` fusionado (fast-forward sin conflictos).

Sistema visual: [`../../MONOCHROME-DESIGN-SYSTEM.md`](../../MONOCHROME-DESIGN-SYSTEM.md).
Valores: `src/monochrome_tokens.h`. Componentes: `src/monochrome.h`.

## Bloque 1 — Auditoría

Estado encontrado, superficie por superficie. «Antes» describe lo que había en el
árbol al empezar; no es una estimación.

| Superficie | Antes | Ahora |
| --- | --- | --- |
| Historial | Un `LISTBOX` con filas de 48 px, cabecera de día fusionada dentro de la primera fila (70 px), un solo elemento seleccionable, estado vacío como una línea de texto gris. | Cabeceras de grupo reales, filas de 48 px con monograma, título y detalle, selección múltiple, estado vacío con tarjeta y frase. |
| Favoritos | Misma lista que historial; la carpeta se repetía en el detalle y no había jerarquía visual. | Agrupación por carpeta con contador, insignia de carpeta, mismas filas y selección múltiple. |
| Privacidad | Cuatro botones con el estado dentro del texto («Cámara · Permitir»), lista de sitios de 12 px, siete botones sueltos al pie. | Tarjeta de resumen con datos reales, filas de sitio con contadores, permisos como filas con insignia, mantenimiento agrupado, estado vacío y confirmación que explica la consecuencia. |
| Descargas | Filas de 46 px, estado dentro de una cadena, sin barra de progreso, sin estado vacío. | Filas de 52 px con barra determinada, una insignia por estado, subtítulo, estado vacío, «Previous/Next» en lugar de `<`/`>`. |
| Panel de mandos | Tema claro con azul fijo (`RGB(40,60,160)`, `RGB(238,240,248)`), texto de contraste alto ilegible sobre el resaltado del sistema. | Paleta resuelta, sin azul, texto que sigue el resaltado del sistema en contraste alto. |
| Perfiles / Ajustes | Espaciados de 12–20 px mezclados, filas de navegación de 30–32 px, sin subtítulo en perfiles. | Escala 4/8/12/16/24, filas de 44 px, navegación de 34 px, botón primario único, reacción a `WM_SETTINGCHANGE`. |
| Feather | Filas de 26–28 px, textos largos pegados a los controles. | Filas de 32–34 px, bloques separados por 16 px, misma jerarquía que el resto. |
| Importación | Filas de lista por defecto. | Filas de 40 px y el mismo vocabulario visual. |
| Iconos | Mezcla de iconos de sistema, iniciales y glifos D2D sin criterio. | Monograma tipográfico en todas las listas; los glifos del panel de mandos se mantienen porque ya existían. |
| Acento | Azul `#5268D9` en `slate_tokens.h` y azules fijos en el panel de mandos. | Un solo acento: la tinta. Sin azul en ninguna superficie. |

Problemas que **no** se tocaron a propósito:

- Los iconos de sitio reales (favicons) no se dibujan en historial: el host solo
  guarda iconos por pestaña abierta, no por visita. La fila muestra un monograma
  del dominio y **no** afirma que sea el favicon de la web.
- La vista de descargas no ofrece «abrir archivo»: el backend no expone esa
  operación y no se inventó un botón que no funcionaría.
- No hay vista propia de «sesiones» ni «recuperación»: la restauración se hace
  desde el panel de mandos y las copias desde Privacidad. No se creó una pantalla
  que simule algo que no existe.

## Bloques 2–6 — Superficies y componentes

- **Historial y Favoritos** (`library_panel.cpp`, `resources/library.rc`):
  cabeceras de día y de carpeta con contador, búsqueda con campo ancho y cue
  banner, filas con monograma, `LBS_EXTENDEDSEL`, eliminación múltiple
  confirmada y secuenciada (una mutación a la vez), `Delete` en la lista,
  `Enter` abre, estado vacío distinto para «no hay nada» y «sin resultados».
  Almacenamiento, paginación, exportación y orden no cambian.
- **Privacidad** (`privacy_panel.cpp`, `resources/privacy.rc`): resumen
  calculado de la respuesta real del inventario (sitios, visitas, favoritos,
  descargas), lista de sitios con detalle, permisos con insignia
  Allow/Block/Ask, mantenimiento agrupado, `Refresh`, estado vacío y aviso de
  irreversibilidad al borrar un sitio. Los mecanismos de seguridad, los seriales
  y la política de permisos no cambian.
- **Descargas** (`download_manager.cpp`, `resources/downloads.rc`): barra de
  progreso determinada desde bytes reales, una insignia por estado, origen
  discreto, estado vacío y pie ordenado. La cancelación, la cola acotada y el
  cierre diferido siguen igual.
- **Panel de mandos** (`main_menu.cpp`): paleta resuelta, superficies y texto
  por esquema, raíl de selección, secciones intactas.
- **Perfiles, Ajustes, Importación, Feather**
  (`profiles.cpp`, `profiles.rc`, `feather.rc`, `bookmark_import.cpp`,
  `feather_engine.cpp`): rejilla de 4/8/16, filas más altas, tipografía del
  tema, reacción a cambios de tema del sistema.
- **Componentes** (`monochrome.h`): `SectionHeader`, `Card`, `ListRow`,
  `EmptyState`, `Badge`, `FocusRing`, `Progress`, `Divider`, `Monogram`,
  `Fonts`, `Palette`, `Resolve`, `MotionAllowed`, `Fade`. Todos toman tokens;
  ninguno declara colores.

## Bloque 7 — Transiciones

- Aparición y cierre de paneles con `mono::Fade` (120/90 ms) solo si
  `SPI_GETCLIENTAREAANIMATION` está activo y no hay contraste alto.
- Hover, selección y foco son cambios de estado inmediatos, sin temporizador:
  son transiciones de pintado, no animaciones.
- No hay animaciones permanentes ni bucles.

## Bloque 8 — Responsive y accesibilidad

- Todo el dibujo usa `Px()` sobre `GetDpiForWindow`; los recursos siguen en
  unidades de diálogo.
- Los paneles nuevos caben en 1280×720 sin scroll: historial 452×398 DLU,
  privacidad 472×412, descargas 380×314, Feather 440×400.
- Foco visible propio (no depende del hover), orden de tabulación del recurso,
  nombres accesibles en las listas (`LB_ADDSTRING` con título, detalle y fecha).
- Contraste AA verificado por prueba (33 comprobaciones). El test encontró un
  gris terciario a 4,18:1 y se corrigió a 4,6:1.

## Bloque 9 — Calidad visual

- `docs/monochrome/preview.html`: prueba de diseño autocontenida con las cinco
  superficies y ambos esquemas, con los mismos tokens y medidas. **No** es una
  captura del navegador en ejecución.
- Capturas renderizadas desde esa página en el navegador de este entorno, a 560 px de
  ancho (vista estrecha, que también comprueba el bloque 8):
  `docs/monochrome/captures/pearl.png` y `docs/monochrome/captures/obsidian.png`.
  Son capturas de la prueba de diseño, **no** de NORT en Windows.
- La verificación nativa queda pendiente en Windows (ver abajo).

## Bloque 7 — Premium panels & visual polish

Pasada de densidad y estados sobre las superficies del bloque 2, guiada por la
skill UI/UX Pro Max (v2.15.0) y sus reglas de la industria: minimalismo/suizo,
estados vacíos con una frase y una acción, carga con esqueleto estable en lugar
de texto o spinner, espacio reservado para insignias y contadores, estado activo
siempre visible y movimiento con tokens compartidos (200–250 ms; aquí no hay
timers, el estado cambia en el mismo mensaje).

| Cambio | Antes | Ahora |
| --- | --- | --- |
| Densidad de lista | Filas de 54 px, cabecera de grupo de 30 px. | Filas de 48 px, cabecera de 26 px, mismo monograma de 32 px y área de clic ≥ 40 px. |
| Descargas | Filas de 56 px. | Filas de 52 px; la barra y la insignia no cambian de sitio. |
| Carga | «Loading…» como única señal, lista vacía durante la consulta. | Cuatro filas esqueleto de altura real mientras `request_` está vivo, en historial y en privacidad; el texto accesible sigue anunciando «Reading…». Sin animación ni timer. |
| Error | El fallo se leía como texto secundario. | La misma línea de estado se pinta en `danger` con `WM_CTLCOLORSTATIC`; solo hay un mensaje a la vez y no se duplica en un banner. |
| Buscador | Solo «Search»; borrar exigía seleccionar el texto. | Botón «Clear» que aparece con texto y desaparece vacío, más `Esc` dentro del campo. |
| Barras de desplazamiento | Gutter clásico 3D. | `SetWindowTheme(..., L"DarkMode_Explorer")` en listas y edits del esquema oscuro; el claro conserva el tema del sistema. El ancho lo decide el sistema, no se dibuja a mano. |
| Microinteracciones | Hover y pulsación ya existían; el estado de carga no. | Se mantienen hover/press y el fundido existente; el esqueleto y el tono de error son cambios de estado inmediatos (sin animación que consuma CPU). |

Capturas de esta pasada (prueba de diseño, no la app):

- Antes: `docs/monochrome/captures/before-pearl.png`, `before-obsidian.png`.
- Después: `docs/monochrome/captures/pearl.png`, `obsidian.png` (560 px de ancho).

## Bloque 8 — Nocturne (M0086.2)

Tres propuestas completas, mismo contenido y mismas superficies, en
`docs/monochrome/proposals/` (`a-inkglass`, `b-quartz`, `c-nocturne`), con capturas
Pearl/Obsidian en `proposals/captures/` y la comparación en `proposals/index.html`.
Criterios y pesos: jerarquía, profundidad, identidad en ambos esquemas, fidelidad
alcanzable en Win32, coste de dibujo, contraste del peor par de texto, iconos y
presupuesto de movimiento.

| Propuesta | Peso | Motivo |
| --- | --- | --- |
| Inkglass | 7,2 | Profundidad por desenfoque: no hay blur barato por tarjeta dentro de un diálogo; su texto secundario en Pearl baja de 4,5:1. |
| Quartz Index | 8,4 | El más barato y con identidad editorial fuerte, pero sin profundidad. |
| **Nocturne** | **8,9** | Luz de canto + rampas + elevación contenida; todo dibujable en GDI, sin blur ni bitmaps. |

Implementación nativa (no solo la maqueta):

- `mono::GradientV`, `GradientRound`, `TopLight`, `Outline`, `HighlightColor`,
  `ShadowColor` y `Backdrop` en `src/monochrome.h`.
- `mono::Card` y `mono::ListRow` usan el material; `Theme::Button` dibuja el
  primario con rampa y canto; `Theme::Refresh` añade esquinas DWM y borde.
- `mono::DrawIcon` + `mono::IconTile`: 13 iconos vectoriales sin fuente ni atlas;
  los estados vacíos de Historial/Favoritos, Privacidad y Descargas llevan su
  icono (reloj, estrella, escudo, descarga).
- `mono::Backdrop` en `WM_ERASEBKGND` de Historial/Favoritos, Privacidad y
  Descargas: rampa vertical del canvas, sin blur.
- Filas en reposo: relleno sólido; solo hover/selección usan gradiente. Monograma
  sólido con canto claro. Ninguna ruta crea bitmaps, hilos ni timers.

Pruebas de esta pasada: 24/24 unidades C++ con Zig, `monochrome_tokens` 33/33,
Rust 87/87, FFI 32/32, contrato de privacidad ok, pruebas de host ok, HTML de la
prueba de diseño sin desajustes. Capturas: `docs/monochrome/captures/pearl.png` y
`obsidian.png` (después), `before-*.png` (pasada anterior).

Pendiente de verificar en Windows (no hay runtime aquí):

1. Que el degradado por bandas no muestre banding a 100/150/200 % y con ClearType.
2. Alto contraste: todos los caminos deben caer en el relleno sólido del sistema
   (incluidos iconos, botón primario y estados vacíos).
3. Esquinas DWM y borde en Windows 10 (atributos 33/34 no existen) y Windows 11.
4. Que el material de ventana (Mica) no lave la rampa del canvas; si lo hace,
   subir el contraste de `Backdrop` es un cambio de una línea.
5. Repintado al hacer hover sobre una lista larga: medir con la barra de
   desplazamiento, no solo con tres filas.

## Verificación ejecutada

| Comprobación | Resultado |
| --- | --- |
| `tests/monochrome_tokens_test.cpp` (g++, Linux) | 33/33, incluye AA, tonos, hairline y neutralidad del acento |
| CTest `monochrome_tokens` registrado en `CMakeLists.txt` | sí (se ejecutará en el CI de Windows) |
| Compilación de las 24 unidades C++ con `zig c++ -target x86_64-windows-gnu` | 24/24 (repetida tras el bloque 7) |
| Sintaxis HTML de `preview.html` y de las tres propuestas | sin etiquetas abiertas ni desajustes |
| Rust `cargo fmt --check && cargo test --locked` | ver informe final |
| FFI `tests/ffi_operations_test.py` | 32/32 |
| Pruebas C++ de host (`tab_strip_plan`, `zoom_cache`, `menu_layout`, `session_shape`, `permission_policy`) | ver informe final |

## No verificado

- **No se ejecutó NORT en Windows.** No hay Windows, MSVC ni runtime de CEF en
  este entorno. Por tanto no hay capturas del navegador real, ni comprobación de
  que los recursos `.rc` compilen, ni revisión visual de las ventanas.
- **Los `.rc` no se compilaron**: no hay `windres`/`rc.exe`. Los diálogos nuevos
  están revisados a mano; un error de sintaxis en un recurso solo aparecería al
  compilar en Windows.
- No se midió CPU ni memoria de las superficies nuevas; el alcance es visual.

## Pasos reproducibles para el integrador (Windows)

```powershell
git fetch origin mission-086/monochrome-spaces
git checkout mission-086/monochrome-spaces
cd spikes/cef-shell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure   # incluye monochrome_tokens
```

Después, con un perfil de prueba (`NORT_MONO=light` y `NORT_MONO=dark`):

1. Historial (Ctrl+H): comprobar cabeceras Hoy/Ayer, selección con Ctrl y Shift,
   `Delete` con confirmación, búsqueda sin resultados y con resultados, teclado
   completo (Tab, flechas, Enter, Esc).
2. Favoritos (Ctrl+Shift+O): grupos por carpeta, editar nombre y carpeta,
   exportar HTML.
3. Privacidad: resumen con datos reales, seleccionar sitio, cambiar los cuatro
   permisos, «Datos de la base», «Compactar», «Purgar historial», «Borrar este
   sitio», y que el estado vacío aparezca con un perfil limpio.
4. Descargas (Ctrl+J): descarga en curso (barra y %), completada, cancelada y
   fallida; cambiar carpeta; Ver en carpeta; Previous/Next.
5. Panel de mandos (Ctrl+K): recorrido con flechas, secciones, contraste alto.
6. Ajustes y Perfiles: 100 %, 150 % y 200 % de escala; ventana estrecha.
7. Contraste alto de Windows: todo debe usar colores del sistema y seguir
   legible.

Capturas sugeridas (misma ventana, mismos datos ficticios, antes/después):
historial con 3 grupos, favoritos con 2 carpetas, privacidad con un sitio
seleccionado y un permiso bloqueado, descargas con una transferencia activa y una
completada, panel de mandos con una fila activa. Anotar versión, esquema y escala
junto a cada imagen.

## Riesgos y decisiones

- **Tema claro en el chrome**: la barra de pestañas y la navegación siguen el
  material Liquid oscuro; el cambio de esquema afecta a las superficies internas
  y al panel de mandos. Llevar el claro al chrome exige revisar el material Mica
  y los iconos del marco, y queda fuera de este alcance.
- **Monogramas en lugar de favicons**: decisión consciente; se documenta en la
  fila y aquí. Añadir favicons reales requiere que el host guarde un icono por
  host, no por pestaña.
- **Sin duplicación de datos**: favoritos sigue leyendo una sola tabla; la
  carpeta se muestra como grupo y como insignia, no se almacena dos veces.
- **Privacidad no oculta información**: el resumen añade totales, pero la lista
  de sitios y las acciones siguen completas.

## Bloque 10 — Nocturne 2.0 (M0091)

Transformación de todas las superficies internas sobre 07b6d1d, sin cambiar
tokens ni funciones.

- **Material compartido**: `Elevated`, `Glass`, `Reflection`, `LiftTop`;
  `Card` pasa a ser una envoltura de `Elevated`. Se elimina el material
  ad-hoc de las tarjetas.
- **Componentes**: `SummaryStrip`, `ChoiceRow`, `NavRow`, `Notice`,
  `ErrorState`, `RowState::chevron`, `ListRow(..., Icon)`.
- **Iconos**: 26 glifos vectoriales (antes 13), misma rejilla y grosor.
- **Historial y Favoritos**: selección con rampa, borde y carril degradado;
  chevron; estado de error real cuando el worker no responde; icono `Search`
  cuando el filtro no devuelve nada; cabeceras con regla.
- **Descargas**: icono por estado (descarga, check, alerta, info), pista de
  progreso con rampa y estado de error con salida.
- **Privacidad**: resumen glass, permisos con tira de posición, estado de error
  cuando falla el inventario. El resumen sigue contando lo que devuelve el
  inventario, nunca una cifra cacheada.
- **Bienvenida**: raíl con marca, pasos con icono, carril de selección, progreso
  de paso; escenario con tarjeta glass y marca elevada. La bienvenida ahora
  pinta también su fondo.
- **Ajustes**: índice con icono por categoría y el mismo carril; fondo pintado.
- **Perfiles**: filas con insignia Activo/Siguiente y monograma.
- **Importación y diálogo de texto**: fondo pintado con `Backdrop`.
- **Barras de desplazamiento**: tema Explorer claro y DarkMode_Explorer oscuro.
- **Laboratorio**: `docs/monochrome/lab/` con 14 ventanas, todos los estados,
  ambos esquemas, 1280/1024/430 px y `compare.html` antes/después.
- **Home**: propuesta aislada en `docs/monochrome/home/`; no modifica los
  recursos de Agente 4.

### Verificación ejecutada

- `library_panel.cpp`, `privacy_panel.cpp`, `download_manager.cpp`,
  `profiles.cpp` compilan con Zig/clang para `x86_64-windows-gnu` (C++20).
- Test de tokens: 33/33.
- Páginas del laboratorio y Home capturadas con Chromium en Pearl/Obsidian y a
  1280, 1024 y 430 px; sin desbordamiento horizontal.

### No verificado

- Ejecución real en Windows/MSVC: no hay `windres`, MSVC ni CEF en este host.
  El integrador (Abacus) debe abrir cada panel, revisar banding a 100/150/200 %,
  alto contraste, esquinas DWM y repintado de hover en listas largas.
- El `.rc` no se ha tocado en este bloque; la disposición existente se conserva.

### Integración

Ver `ABACUS-HANDOFF-M0091.md` en la raíz: commits por bloque, materiales
compartidos, compilación en Windows y lista de defectos a reportar.
