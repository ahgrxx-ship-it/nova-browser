# LEVIATHAN — integración

## Rama

- `mission-044/project-leviathan`, creada desde `mission-029/horizon` (`00f8697`).
- No se modificó `main` ni ninguna rama de otro agente.
- Los cambios locales ajenos de Sync (`src/config.rs`, `src/main.rs`,
  `.gitignore`, `.env.example`, `.extraorbital.json`) siguen sin commit y no
  forman parte de esta entrega.

## Archivos de esta entrega

| Archivo | Cambio |
|---|---|
| `resources/home.js` | wallpaper persistente (WebP ≤2560 px), saneado de ajustes y URL, feedback de error, API de prueba sin DOM |
| `resources/new_tab.html` | estado `#wp-feedback` en el diálogo de fondo |
| `tests/home_settings_test.mjs` | regresiones de saneado y URL |
| `src/tab_manager.cpp` | rechazo de desbordamiento de ids en `OpenWorkspace` |
| `tests/tab_manager_test.cpp` | regresión del desbordamiento |
| `src/cef_host.cpp` | `ShowFeather()` reutilizable, comando de palette, fila de menú 40 y `img-src data:` en el CSP de Home |
| `src/main_menu.cpp` | sección RENDIMIENTO con Feather |
| `tests/no_sidebar.cmake` | guard de regresión de la sidebar |
| `tests/home_csp.cmake` | guard del CSP que permite el wallpaper local |
| `CMakeLists.txt` | CTest `home_settings` (si hay Node), `no_sidebar` y `home_csp` |
| `.github/workflows/leviathan.yml` | CI Linux de contratos puros (sin CEF); primera ejecución sin observar |
| `policy/src/storage_ffi.rs` | un `key` erróneo conserva el preview de importación |
| `LEVIATHAN-*.md` | auditoría, estado, benchmarks, integración |

## Compilación

Windows x64 + MSVC + `CEF_ROOT` del binario fijado:

```powershell
cd spikes/cef-shell
./build.ps1            # o cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Linux (solo componentes puros):

```bash
g++ -std=c++20 -Wall -Wextra -Werror -I src tests/tab_manager_test.cpp src/tab_manager.cpp -o /tmp/tm && /tmp/tm
g++ -std=c++20 -Wall -Wextra -Werror -I src tests/menu_layout_test.cpp -o /tmp/ml && /tmp/ml
g++ -std=c++20 -Wall -Wextra -Werror -I src tests/page_commands_test.cpp -o /tmp/pc && /tmp/pc
node tests/home_settings_test.mjs
cmake -DNORT_ROOT=$PWD -P tests/no_sidebar.cmake
```

## Estado

- PROBADO aquí: pruebas puras C++, Node y Rust; guard de sidebar.
- INTEGRADO, no compilado: `cef_host.cpp`, `main_menu.cpp` (requieren CEF).
- BLOQUEADO: build/CTest Windows, CI, cualquier medición del binario.
- Sin artefactos binarios generados: no hay SHA256 que publicar. No se debe
  actualizar `NORT Browser.lnk` desde Cloud.

## Riesgos de integración

- `cef_host.cpp` y `main_menu.cpp` comparten la fila 40; si otro agente usa
  ese id para otra función, renumerar antes de fusionar.
- `ShowFeather` mueve el lambda de estadísticas; el comportamiento debe ser
  idéntico al de Ajustes → Feather.
- El saneado del wallpaper limita data URLs a ~3 MB de texto; imágenes muy
  grandes se rechazan con aviso, no se recortan silenciosamente.
- El guard `no_sidebar` prohíbe los símbolos listados; una futura barra
  lateral legítima necesitaría un nombre nuevo y actualizar el guard.
