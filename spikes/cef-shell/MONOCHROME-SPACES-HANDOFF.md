# M0086 — MONOCHROME SPACES · Handoff

Para el Agente 4 (integrador). Rama: `mission-086/monochrome-spaces`, basada en
`main` (`a85b8ac`) + `mission-081/limitless-quantum` fusionado. `main` no se ha
tocado; `mission-075/final-strike-integration` tampoco.

## Qué entra

| Commit | Contenido |
| --- | --- |
| `6e584e5` | Sistema Monochrome (`monochrome.h`, tokens, tema compartido), Historial y Favoritos reconstruidos. |
| `46da11c` | Privacidad y Descargas reconstruidas. |
| `c22b21e` | Panel de mandos con paleta resuelta; Perfiles, Ajustes, Importación y Feather reespaciados; tokens sin dependencia de Windows + prueba de contraste. |
| (docs) | `MONOCHROME-DESIGN-SYSTEM.md`, este handoff, estado y prueba visual. |

## Orden de integración sugerido

1. **Sistema** (`monochrome_tokens.h`, `monochrome.h`, `slate_tokens.h`,
   `slate_dialog.h`). Es la base: sin él, los paneles no compilan. `slate_tokens.h`
   deja de tener azul; cualquier código que esperase `kAccent` azul recibe plata.
2. **Historial y Favoritos** (`library_panel.*`, `library_ids.h`,
   `resources/library.rc`). Añade `LIB_SUBTITLE` (4126) y `LIB_EMPTY` (4127).
3. **Privacidad** (`privacy_panel.*`, `privacy_ids.h`, `resources/privacy.rc`).
   Añade `PRV_SUBTITLE` 4216, `PRV_EMPTY` 4217, `PRV_SUMMARY` 4218,
   `PRV_MAINT_LABEL` 4219, `PRV_LIST_LABEL` 4220.
4. **Descargas** (`download_manager.*`, `resources/downloads.rc`). Usa los ids
   250 (subtítulo) y 251 (estado vacío), nuevos.
5. **Panel de mandos** (`main_menu.cpp`) y **resto de diálogos**
   (`profiles.cpp`, `profiles.rc`, `feather.rc`, `feather_engine.cpp`,
   `bookmark_import.cpp`).
6. **Prueba** (`tests/monochrome_tokens_test.cpp`, `CMakeLists.txt`).

Los recursos `.rc` cambiaron de tamaño y de coordenadas: si otra rama tocó
`library.rc`, `privacy.rc`, `downloads.rc`, `profiles.rc` o `feather.rc`, hay que
resolver a mano. Los identificadores nuevos evitan colisiones con lo existente.

## Contrato que no cambia

- Operaciones del worker de almacenamiento (`BrowserData::Op`): mismas
  peticiones, mismos campos, mismos seriales.
- Política de permisos y su aplicación en CEF (`permission_policy.h`).
- Seguridad de descargas: URL validada, nombre saneado, cola acotada, cierre
  diferido, sin `Continue` antes de la aprobación.
- Exportación de favoritos, importación de HTML/JSON y sus confirmaciones.
- Ninguna vista nueva simula una función inexistente.

## Coordinación

- **Fortress (ajustes)**: esta rama solo cambia la presentación de
  `profiles.cpp`/`profiles.rc` (diálogos 110, 120, 160, 370). No añade ni quita
  ajustes. Si Fortress está reescribiendo Ajustes, conservar su lógica y aplicar
  aquí solo el tema y la rejilla de espacio.
- **OpenCode (componentes comunes)**: `monochrome.h` es la propuesta de
  componentes. Si OpenCode define otra capa, debe leer los tokens de
  `monochrome_tokens.h` y no crear una segunda paleta.
- **CORE-X / Phantom**: no se tocó nada del motor, de la tira de pestañas ni del
  host CEF; el único cambio fuera de las superficies es el panel de mandos.

## Verificación pendiente (Windows)

El entorno de esta misión no ejecuta Windows. Antes de dar la misión por
cerrada:

```powershell
cd spikes/cef-shell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

y la lista de comprobaciones manuales de `MONOCHROME-SPACES-STATUS.md`
(historial, favoritos, privacidad, descargas, panel de mandos, ajustes, DPI y
contraste alto). Hasta entonces, la misión está **integrada y compilada en
Linux, no vista en Windows**.

## Cómo revertir una superficie

Cada superficie es independiente: revertir `library_panel.cpp` y
`resources/library.rc` juntos devuelve Historial y Favoritos al estado anterior
sin tocar el resto, porque el tema compartido mantiene la API
(`Theme::Init/Colors/Button/Row`, `slate::Px`, `slate::Brush`).
