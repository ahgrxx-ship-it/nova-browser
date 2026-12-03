# PROJECT LIMITLESS SINGULARITY — integración para Codex

## Rama y commits

`mission-067/limitless-singularity` (remoto `ahgrxx-ship-it/nova-browser`),
partiendo de `c41e545`. `main` no se toca.

| Commit | Tema | Riesgo |
|---|---|---|
| `1ce29bf` | Sugerencias sin ordenar la ventana completa | Bajo: misma semántica y orden, solo menos trabajo |
| `b504c26` | `WasHidden` en pestañas y ventana | **Medio**: cambia comportamiento de CEF; validar abajo |
| `c93bd34` | `tests/bench/windows_cpu.ps1` | Nulo: no entra en el build |
| docs | estado, benchmarks, arquitectura, integración | Nulo |

## Orden de integración

1. Recompilar `policy` (Rust) y el shell completo. La base de datos **no cambia
   de esquema** en esta rama (sigue v10 de LIMITLESS).
2. Aplicar `native_shell.h` + `native_shell.cpp` + `cef_host.cpp` juntos: el
   método `WindowVisibilityChanged` es virtual puro en la interfaz, así que un
   merge parcial no compila (falla en compilación, nunca en ejecución).
3. `tests/bench/windows_cpu.ps1` no necesita registro en CMake; se ejecuta a
   mano tras empaquetar.

## Validación obligatoria en Windows (no hecha aquí)

Con `build.ps1` + `ctest` + `tests/sentinel/run_all.py` en verde, probar a mano:

| # | Prueba | Resultado esperado |
|---|---|---|
| V1 | Abrir 5 pestañas pesadas (YouTube, Maps, un foro largo) y reproducir vídeo en la primera | El vídeo no se entrecorta; CPU del árbol baja respecto a antes |
| V2 | Cambiar a otra pestaña y volver | La página se repinta completa al volver, sin franjas negras ni congelados |
| V3 | Reproducir audio en una pestaña y cambiar a otra | **El audio sigue sonando** (CEF mantiene el audio con `WasHidden`); si se corta, es regresión y se revierte |
| V4 | Minimizar durante la reproducción | CPU del árbol cae a ~0; al restaurar, el vídeo continúa |
| V5 | Formulario a medio rellenar → cambiar de pestaña → volver | El contenido y el foco se conservan |
| V6 | Llamada de cámara/micrófono en una pestaña y cambio de pestaña | No se concede ni se deniega nada por el cambio |
| V7 | Pestaña abierta en segundo plano (`Ctrl+T` desde enlace) | No compone hasta seleccionarla; no hay parpadeo |
| V8 | Cerrar la ventana con pestañas ocultas | Cierre normal, sin bloqueo (los callbacks de cierre no cambian) |

Si V1–V8 pasan, medir con el script:

```powershell
.\tests\bench\windows_cpu.ps1 -Exe .\build\Release\nort.exe -Scenario youtube -Seconds 90
.\tests\bench\windows_cpu.ps1 -Scenario idle -Seconds 120
```

Comparar contra el build de `c41e545` con el mismo perfil y el mismo vídeo.
Publicar mediana de dos pasadas. Si el cambio de visibilidad no mejora y V1–V8
no aportan nada, revertir `b504c26`: es un commit independiente.

## Qué NO debe mergearse sin decisión

- `policy/src/liquid/` sigue con avisos de clippy y tres stubs
  (`get_key_state`, `star(_, filled)`, grosor de `menu`). Limpiarlos requiere
  revisión visual; no se tocaron.
- La corrección de la caché de permisos (L-10) **no está implementada**: aplazar
  un callback de permiso sin probarlo en Windows puede dejar páginas esperando.
  El diseño está en `LIMITLESS-BACKLOG` si se quiere abordar con tiempo de
  prueba real.
- Cualquier cambio de esquema futuro debe respetar v10 y el `quick_check` de
  `Store::open`.

## Comprobaciones rápidas antes de fusionar

```bash
cd spikes/cef-shell/policy && cargo fmt --check && cargo test --locked   # 67/67
cd .. && python3 tests/ffi_operations_test.py .                          # 32
python3 tests/privacy_panel_contract_test.py .                           # ok
```

Barrido de compilación Windows sin MSVC (Zig + cabeceras CEF):

```bash
ZIG=/ruta/zig; CEF=/ruta/cef_windows64
for f in src/*.cpp; do $ZIG c++ -target x86_64-windows-gnu -std=c++20 -c \
  -DNOMINMAX -DUNICODE -D_UNICODE -I "$CEF" -I <build>/gen -I src -I resources \
  "$f" -o /tmp/$(basename "$f").o || echo "FAIL $f"; done
```

(`<build>/gen` debe contener el `new_tab_html.h` generado por CMake.)
