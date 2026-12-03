# MONOCHROME EXPERIENCE — HANDOFF (M0088)

Rama: `mission-088/monochrome-experience`
Base: `mission-082/project-unification` (ef663c0)
Último commit: `91ed658`
Build: `C:\Users\Admin\Desktop\nort\build\genesis-candidate` (NORT.exe + NORT.dll, 0 errores)

Este documento dice qué está hecho, qué está medido, qué se rompió por el camino y
qué queda pendiente. Está escrito para que Agente 4 pueda integrar de forma
selectiva sin leer todo el diff.

---

## 1. Lo que se entrega

| Bloque | Estado | Archivos |
| --- | --- | --- |
| 1 · Barra de pestañas (geometría, paleta, placa) | **Hecho** | `src/monochrome_tab.h/.cpp`, `tests/monochrome_tab_test.cpp` |
| 2 · Motor de movimiento (reloj, curvas, deslizamiento) | **Hecho** | `src/monochrome_motion.h/.cpp`, `tests/monochrome_motion_test.cpp` |
| 3 · Material de controles (un solo registro) | **Hecho** | `src/monochrome_control.h/.cpp`, `tests/monochrome_control_test.cpp` |
| 4 · Geometría del chrome (44/46, campo 34) | **Hecho** | `native_shell.cpp`, `liquid_tokens.h` |
| 5 · Laboratorio visual (3 propuestas navegables) | **Hecho** | `build/previews/lab.html/.css/.js` |
| 6 · Capturas reales antes/después + medidas | **Hecho** | `build/after-*.png`, `build/chrome-zoom.png` |
| 7 · Arrastre con raíl, previsualizaciones, tooltips, findbar, audio, grupos | **Pendiente** | — |
| 8 · Modo Pearl en el chrome nativo | **Pendiente** | solo existe en el laboratorio |

Todo lo marcado "Hecho" compila, pasa sus tests y está verificado sobre una
captura real del proceso.

---

## 2. Los cuatro defectos que estaban escondidos

Se encontraron midiendo píxeles en capturas, no leyendo código. Cada uno tapaba
al siguiente; arreglar solo uno no cambiaba nada en pantalla.

1. **La placa no se pintaba nunca.** `DrawTabs` recalculaba la fila sobre el
   rect cliente de la barra (44 px) y luego la encogía 6 px arriba y abajo: altura
   negativa, D2D rechazaba la geometría y el tab activo salía como texto sobre el
   fondo. Ahora la fila usa el rect del slot que posee el control.

2. **Todas las superficies compartían un gradiente cacheado.**
   `VerticalGradient` guardaba un `static` con los dos colores de la primera
   llamada; a partir de ahí **toda** superficie pintada con `PaintSurface` usaba
   ese color. La placa heredaba el tono del chrome y desaparecía. Ahora el brush
   se crea por llamada y sus coordenadas siguen al rect.

3. **El fondo y la placa tenían el mismo valor.** Medido: placa `#26262A` sobre
   banda `#0A0A0D` = 14 niveles. Invisible en pantalla. Ahora `#3A3A42 → #222227`
   (2,6:1) y la banda es un token (`kStripRef`) que pintan igual el shell y el
   `WM_ERASEBKGND` del control, así que no pueden discrepar.

4. **El chrome iba apretado.** Barra de 40 px con fila de 32 y sin aire; ahora
   44 px con la fila centrada, toolbar de 46 px y campo de 34 px (antes 28).

Además: el campo de dirección se dibuja con `FieldSurface` del material común, su
control de edición se apoya en `kFieldRef` (el extremo inferior del campo, no el
chrome más claro de detrás) y favorito/búsqueda viven **dentro** del campo.

**Regresión corregida de paso:** `liquid_paint.cpp` dependía de que `windows.h`
definiera `min`/`max`; fallaba al incluirlo desde una unidad que define
`NOMINMAX`. Y `slate_dialog.h` ocultaba el token `border` con una variable local.

---

## 3. Medidas reales (proceso en ejecución, no estimaciones)

Navegación real a `example.com`, 5 pestañas nuevas, 4 anchos de ventana:

| Momento | CPU |
| --- | --- |
| En reposo | **0,52 %** de un núcleo |
| Tras navegar | 0,78 % |
| Tras 5 pestañas nuevas | 4,69 % |
| Tras 3 redimensionados | 0,00 % |

Reloj de movimiento: un solo `SetTimer` de 16 ms, **solo mientras algo se mueve**;
se apaga al asentarse. Las acciones nunca esperan a la animación.

Tests: `monochrome_tab` (17), `monochrome_motion`, `monochrome_control` (28)
— todos en verde.

---

## 4. El material, decisión por decisión

`src/monochrome_control.h` es el registro único. Roles: `Ghost` (navegación, nada
en reposo), `Capsule` (las dos acciones siempre presentes), `Field` (cristal
hundido), `Window` (caption), `Accent`.

- **Un control en reposo es invisible**: sin borde, sin placa, solo tinta. El
  lavado llega como luz, no como caja.
- **La luz sigue al puntero** (`LightAt`): un control ancho se lee como superficie
  con foco de luz, no como rectángulo que se enciende.
- **El foco no cambia el tamaño**: la placa suelta su borde y el glow se pinta
  fuera, con dos trazos concéntricos (sin blur).
- **El botón de cerrar es el único sitio con tono**, y solo bajo el puntero.
- **El indicador de seguridad es plata, nunca verde**: este navegador no usa un
  color para afirmar que algo es seguro.
- Un `Ghost` en reposo **no pinta nada**: se ahorra un viaje a D2D por control.

---

## 5. Laboratorio visual

`build/previews/lab.html` — tres propuestas con **el mismo esqueleto** (solo cambia
el material, la tinta y la luz), que es la única comparación honesta. Cada control
del preview está descrito con el mismo registro que usa el código nativo.

- **A · Liquid Obsidian**: cristal oscuro, profundidad.
- **B · Pearl Duality** (elegida): lienzo perla + campo y barra obsidiana.
- **C · Monochrome Future**: negro puro, precisión.

**Por qué B:** el problema real de A y C era el lienzo oscuro sobre contenido
oscuro — la página no tenía dónde empezar. B resuelve eso sin renunciar al cristal
oscuro donde el usuario actúa.

El laboratorio también documenta el comportamiento en ventana estrecha (760 y
620 px): qué se pliega primero y en qué orden.

---

## 6. Coordinación — leído, no pisado

- `mission-085/monochrome-interface`: aplicó Liquid Glass a menú, diálogos y
  ajustes. **No la duplico**; el material de controles de esta misión convive.
- `mission-086/monochrome-spaces`: publicó el sistema canónico
  (`monochrome_tokens.h`, `monochrome.h`, `MONOCHROME-DESIGN-SYSTEM.md`).
  **Me lo traje con un merge limpio** (`2751787`) en vez de mantener una cuarta
  paleta. No toca ningún archivo de esta misión.
- `native_shell.cpp`, `monochrome_tab.*`, `monochrome_motion.*`,
  `monochrome_control.*`: son míos; nadie más los toca.
- `main` intacto. Sin force-push. Sin instalaciones CEF nuevas.

---

## 7. Lo que NO está hecho (honesto)

- **Arrastre completo**: existe el umbral de 4 px, el reorden y el raíl con
  fundido, pero **no** las previsualizaciones de pestaña ni la animación de
  deslizamiento de las filas durante el arrastre.
- **Modo Pearl nativo**: solo está en el laboratorio. El chrome real es Obsidian.
- **Tooltips, findbar, indicadores de audio, grupos/workspaces**: diseñados en el
  laboratorio, no implementados en el shell nativo.
- **Captura en vídeo/GIF**: no disponible en este entorno (captura GDI por
  fotogramas, sin grabador). Las medidas de CPU sí son reales.
- **Validación visual multi-DPI**: se probaron 4 anchos de ventana; no se cambió
  la escala DPI del sistema durante las pruebas.

---

## 8. Cómo lo verifica Agente 4 en 5 minutos

```
build\genesis-full.cmd                  # compila
build\genesis-candidate\Release\monochrome_tab_test.exe
build\genesis-candidate\Release\monochrome_motion_test.exe
build\genesis-candidate\Release\monochrome_control_test.exe
python build\focus_capture.py out.png   # captura el proceso real, no la pantalla
python build\nav_probe.py               # navega, abre pestañas, mide CPU
```

`focus_capture.py` usa `PrintWindow` con `PW_RENDERFULLCONTENT`: captura la ventana
aunque haya otra encima. Es la herramienta que reveló los cuatro defectos.

---

## 9. Propuestas aisladas para integrar selectivamente

1. **`VerticalGradient` sin caché** (`liquid_paint.cpp`): cualquier superficie del
   navegador que usara `PaintSurface` estaba pintando con el color de la primera
   superficie dibujada. Es un bug de todo el shell, no solo de la barra.
2. **`NOMINMAX` en `liquid_paint.cpp`**: el archivo no compila desde una unidad
   con `NOMINMAX`. Afecta a cualquiera que incluya el header.
3. **`border` local en `slate_dialog.h`**: oculta el token homónimo para todos los
   que incluyen el header.
4. **Geometría del chrome** (44/46/34): si Agente 4 rehace el layout, estos tres
   valores y el `strip_row` centrado son la base.
