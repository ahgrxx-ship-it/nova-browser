# OBSIDIAN — Estado (M0057)

- Rama `mission-057/fortress-obsidian` (desde `783c738`)
- Worktree: `Desktop/NORT-Elegance`
- Build: `NORT-Builds/M0057-Obsidian/build/package`
- Fecha: 2026-12-02

## Implementado (código real, no mockup)

- **Glifos nuevos** (`vector_icons.h`): `ZoomIn`, `ZoomOut`, `ZoomReset`, `Tabs`,
  `Activity`, `Compass` (marca brújula-diamante). Trazo uniforme, rejilla 24.
- **Menú premium** (`main_menu.cpp`): secciones NAVEGACIÓN · ZOOM · PESTAÑAS ·
  DESCARGAS · EXTENSIONES · AJUSTES; cabecera con glifo `Compass`; filas alineadas,
  atajos discretos, teclado/Esc/clic exterior/DPI ya existentes.
- **Zoom funcional**: filas 10/11/12 → `ExecutePageCommand(ZoomOut/Reset/In)`.
- **Lista de pestañas**: fila 13 → `NativeShell::ShowTabList()` (hecho público).
- **Privacidad/Rendimiento**: omitidas (sin backend real) para no crear stubs.

## Verificación

- Build CEF Release OK · CTest **5/5** · Rust **58/58** · `smoke.ps1` ciclo 1 OK.
- CPU: sin timers gráficos permanentes; glyphs `thread_local`; repintado on-demand.

## Hashes (SHA256)

- NORT.dll `D1C48E70728FEFAE51871CC8157B751CB5749A7111FE80623E5E659E1F546CC7`
- NORT.exe `9C24850C74B223CC019E2631FCC5B29EC177812D27161538F9EB3EC1E69C8EEF`
- `SHA256SUMS.txt` (18 archivos).

## Pendiente

- Home Obsidiana: **ya compliant** (brújula, buscador centrado, isla de accesos,
  wallpaper, sin sidebar, paleta obsidiana) — sin cambios necesarios; fallback = actual.
- Settings agrupado por secciones (recurso `profiles.rc` id 160): pendiente, requiere GUI.
- Capturas reales GUI (requieren sesión interactiva).
- Enlazar Privacy/Performance cuando Verde tenga backend.