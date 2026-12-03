# M0091 — NOCTURNE ULTRA · handoff para Abacus

Abacus es el integrador provisional. Este documento es el contrato de esta
pasada: qué cambió, en qué commit, qué se comparte y qué falta comprobar en NORT
real. **Ningún panel se considera terminado hasta verlo funcionando en Windows.**

Rama: `mission-086/monochrome-spaces`, sobre `07b6d1d`. `main` no se toca.

## 1. Bloques y commits

Cada bloque es un commit independiente; se pueden integrar por separado.

| # | Commit | Contenido | Depende de |
| --- | --- | --- | --- |
| 1 | `feat(ui): Nocturne 2.0 material and shared components` | `src/monochrome.h`, `src/slate_dialog.h`: `Elevated`, `Glass`, `Reflection`, `LiftTop`, `SummaryStrip`, `ChoiceRow`, `NavRow`, `Notice`, `ErrorState`, 13 iconos nuevos, filas y botones. | — |
| 2 | `feat(ui): rebuild history, favorites, downloads and privacy` | `library_panel.cpp`, `privacy_panel.cpp`, `download_manager.cpp`. | 1 |
| 3 | `feat(ui): rebuild welcome, settings, profiles and prompts` | `profiles.cpp`, `text_prompt.cpp`, `bookmark_import.cpp`. | 1 |
| 4 | `docs(ui): Nocturne 2.0 laboratory and before/after captures` | `docs/monochrome/lab/**`. | — |
| 5 | `docs(ui): isolated Home proposal` | `docs/monochrome/home/**`. | — |
| 6 | `docs(ui): design system, status and Abacus handoff` | `MONOCHROME-DESIGN-SYSTEM.md`, `spikes/cef-shell/MONOCHROME-SPACES-STATUS.md`, este archivo. | 1–5 |

No hay cambios en `.rc`, ni en `CMakeLists.txt`, ni en `resources/new_tab.html`,
`resources/home.js` (Agente 4), ni en Rust.

## 2. Materiales compartidos (no duplicar)

Todo está en `spikes/cef-shell/src/monochrome.h`, namespace `nort::mono`:

- **Superficie**: `Elevated(...)`, `Glass(...)`, `Card(...)` (envoltura).
- **Luz**: `TopLight`, `Reflection`, `HighlightColor`, `ShadowColor`, `LiftTop`.
- **Relleno**: `GradientV`, `GradientRound`, `Outline`, `Rounded`, `Fill`.
- **Lista**: `ListRow(..., Icon = Icon::None)`, `RowState{selected, hovered,
  focused, disabled, grouped, chevron}`.
- **Navegación**: `NavRow`, `SectionHeader` (con regla), `Badge`, `Monogram`.
- **Estados**: `SummaryStrip`, `Notice`, `EmptyState(..., tone)`, `ErrorState`,
  `Skeleton`, `Progress`.
- **Iconos**: `Icon{...26...}` + `DrawIcon` + `IconTile`. Rejilla 24, trazo 1,4 px.
- **Ventana**: `Backdrop`, `Fade`, `Brush`.

Reglas que no se negocian:

1. Tokens solo en `monochrome_tokens.h`. No crear una segunda paleta.
2. Nada de blur por tarjeta, DIB ni D2D por tarjeta; el material de ventana
   sigue en `liquid::ApplyMainWindow` (Mica).
3. Color nunca solo: una insignia lleva palabra, una selección lleva carril.
4. Alto contraste: todo cae a relleno sólido del sistema.
5. Movimiento opcional; nada anima en bucle.

## 3. Qué se ha implementado

- Historial, Favoritos, Descargas, Privacidad y almacenamiento.
- Bienvenida, Ajustes, Perfiles, Importación de favoritos, diálogo de texto.
- Estados vacío, error, carga y filtro sin resultados en esas superficies.
- Barras de desplazamiento claras/oscuras.
- Laboratorio visual con 14 ventanas, ambos esquemas y 1280/1024/430 px.
- Propuesta de Home aislada (HTML), sin integrar en el arranque real.

Pendiente por diseño, no por falta de tiempo:

- **Páginas internas de error de red**: hoy las dibuja CEF. Una página propia
  requiere un `CefResourceHandler` nuevo; el laboratorio ya fija el diseño.
- **Centro de notificaciones**: no existe como superficie nativa. El permiso de
  notificaciones sí es real (Privacidad) y los avisos usan `Notice`.
- **Home real**: propuesta aislada; la integración corresponde a Agente 4/Abacus.

## 4. Compilar en Windows

Desde `spikes/cef-shell`, con VS Build Tools y el CEF ya cacheado:

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

Alternativa: `./build.ps1` (misma configuración). No descargar CEF otra vez si
`build/` ya lo tiene.

Para forzar un esquema sin tocar el perfil:

```powershell
$env:NORT_MONO = "light"   # o "dark"
.\build\Release\NORT.exe
```

## 5. Verificación mínima (por panel)

Datos: perfil de prueba con 3 grupos de historial, 2 carpetas de favoritos, un
sitio con permiso bloqueado, una descarga activa y una completada.

1. **Abrir cada panel** en Pearl y Obsidian; alternar el modo de Windows y
   comprobar que `WM_SETTINGCHANGE` repinta sin cerrar.
2. **DPI**: 100 %, 150 %, 200 %. Buscar banding en rampas y textos cortados.
   Ajustar solo si aparece; el material está calculado con `MulDiv`.
3. **Alto contraste**: activar; todo debe ser relleno sólido y texto del sistema.
4. **Hover en lista larga**: desplazar y mover el ratón; sin parpadeo ni
   reordenación. El hover solo repinta la fila.
5. **Selección múltiple** en Historial/Favoritos: carril y borde en cada fila.
6. **Error real**: detener el worker de almacenamiento y abrir Historial,
   Descargas y Privacidad. Debe verse `ErrorState`, no una lista vacía.
7. **Vacío real**: perfil nuevo. Debe verse el estado vacío con su icono.
8. **Esquinas DWM**: Win10 y Win11; el borde debe seguir el tema.
9. **Ajustes**: el índice debe mostrar icono por categoría y el carril.
10. **Bienvenida**: primera ejecución; raíl, pasos y progreso de paso.

## 6. Defectos: cómo reportarlos

Abre un comentario en el chat de M0091 con: panel, esquema, DPI, pasos, captura
y comportamiento esperado. No parchees `monochrome.h` en paralelo: los cambios
de material se consolidan aquí para que no haya dos recetas.

## 7. Capturas de referencia

- `spikes/cef-shell/docs/monochrome/lab/captures/` — laboratorio (Pearl,
  Obsidian, 1280/1024/430).
- `spikes/cef-shell/docs/monochrome/lab/compare.html` — antes/después.
- `spikes/cef-shell/docs/monochrome/home/captures/` — Home 1440/768 y minimal.

Las capturas del laboratorio son **prueba de diseño**, no pantallazos de la app.
La validación nativa la aporta Abacus.
