# PROJECT LIMITLESS SINGULARITY — integración para Codex

## Rama y commits

`mission-067/limitless-singularity` (remoto `ahgrxx-ship-it/nova-browser`),
partiendo de `c41e545`. `main` no se toca.

| Commit | Tema | Riesgo |
|---|---|---|
| `1ce29bf` | Sugerencias sin ordenar la ventana completa | Bajo: misma semántica y orden; prueba de equivalencia añadida después |
| `d7d4e8b` | `storage_ffi`: un aviso por ráfaga drenada | Bajo: no cambia la cola ni el ABI; `CefHost` no se toca porque ya drena en bucle |
| `perf(sessions)` | `SaveSession` se salta la serialización cuando nada persistido cambió (`session_shape.h`) | Bajo: solo omite trabajo; la forma se refresca tras enviar |
| `test(storage)` | Equivalencia de sugerencias contra la consulta anterior | Nulo |
| `b504c26` + `9a707ff` | `WasHidden` en pestañas y ventana | **Retirados** por `3b1f954`: API de windowless rendering, inerte en windowed |
| `3b1f954` | Reversión de la propuesta de visibilidad | Nulo: vuelve al estado previo, sin tocar más |
| `c93bd34` | `tests/bench/windows_cpu.ps1` | Nulo: no entra en el build |
| docs | estado, benchmarks, arquitectura, integración | Nulo |

## Orden de integración

1. Recompilar `policy` (Rust) y el shell completo. La base de datos **no cambia
   de esquema** en esta rama (sigue v10 de LIMITLESS).
2. `native_shell.h`, `native_shell.cpp` y `cef_host.cpp` vuelven a su estado
   previo a `b504c26`; no queda ningún método virtual nuevo ni dependencia de
   orden entre ellos por visibilidad.
3. `tests/bench/windows_cpu.ps1` no necesita registro en CMake; se ejecuta a
   mano tras empaquetar.

## Ruta oficial de visibilidad windowed (hipótesis, sin parche)

NORT crea cada navegador con `CefWindowInfo::SetAsChild`; según
`include/cef_browser.h`, `WasHidden` solo aplica con window rendering
deshabilitado, así que la visibilidad se resuelve en la ventana nativa:
`ShowWindow(SW_HIDE)` del contenedor al cambiar de pestaña y el rastreador de
oclusión nativa de Chromium al minimizar (no se desactiva con ningún flag). No
hay código que añadir; lo que falta es comprobar el efecto.

Reproducción verificable en Windows (marca hipótesis, no ahorro):

1. Abrir 5 pestañas pesadas y reproducir vídeo en la primera.
2. Con el arnés, medir 60 s en primer plano.
3. Minimizar 60 s y medir de nuevo; restaurar y comprobar que el vídeo continúa.
4. Cambiar a otra pestaña con audio en la primera: el audio debe seguir; un
   formulario a medio rellenar y una llamada de cámara deben sobrevivir al
   cambio; una descarga en curso debe terminar.
5. Si al minimizar la CPU del árbol no cae, el trabajo restante no está en la
   composición y se documenta con la traza WPR antes de tocar nada.

```powershell
.\tests\bench\windows_cpu.ps1 -Exe .\build\Release\nort.exe -Scenario youtube -Seconds 60
.\tests\bench\windows_cpu.ps1 -Scenario idle -Seconds 60
```

Comparar contra el build de `c41e545` con el mismo perfil y el mismo vídeo;
publicar mediana de dos pasadas.

## Supresión de sesión: conflicto con ATLAS NEMESIS

El cambio de `SaveSession` toca `src/cef_host.cpp`, que Codex posee en
`mission-068/atlas-nemesis` (permisos, cierre, CI). Es un diff pequeño y Local:

- `#include "session_shape.h"` junto a `permission_policy.h`.
- Tres líneas en `SaveSession`: comparación temprana, refresco tras igualdad y
  refresco tras envío aceptado.
- Un miembro `nort::session::Shape saved_shape_;` junto a `saved_session_`.

`session_shape.h`, `tests/session_shape_test.cpp` y la entrada de CTest no
tocan archivos compartidos. Si ATLAS NEMESIS ya cambió `SaveSession`, aplicar
esas tres líneas a su versión en lugar de fusionar el archivo completo.

Validación específica en Windows (además de ctest, que ejecuta
`session_shape`):

| # | Prueba | Resultado esperado |
|---|---|---|
| S1 | Cambiar de pestaña, cerrar y reabrir NORT | Se restaura la pestaña que estaba activa, con títulos y pines |
| S2 | Renombrar grupo, plegarlo, añadir pestaña, reiniciar | Nombre, plegado y pertenencia sobreviven |
| S3 | Editar título de una página tras cargar, reiniciar | El título nuevo es el restaurado |
| S4 | Guardar un espacio de trabajo y reiniciar | El espacio conserva sus URLs y grupos |
| S5 | Simular fallo de almacenamiento (perfil de solo lectura) y volver a un evento | El siguiente evento reintenta el guardado |

## Qué NO debe mergearse sin decisión

- Política de `maintenance::auto`: medido con 100.000 visitas, la poda semanal
  tarda 143 ms y el `VACUUM` inmediato otros 73 ms sobre 14,7 MB, sin reducir el
  archivo (las páginas liberadas se reutilizan). En perfiles de un millón de
  visitas ese `VACUUM` sería de segundos en el worker. No se cambió la política
  porque es una decisión de producto (espacio en disco frente a una pausa
  semanal); la alternativa medida es compactar solo por tamaño, no por
  proporción de páginas libres justo después de podar.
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
cd spikes/cef-shell/policy && cargo fmt --check && cargo test --locked   # 70/70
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

## Integración propuesta para M0070 (rama `integration/limitless-supremacy`)

`mission-068/atlas-nemesis` (`d93c791`) ya contiene lo publicado antes de esta
misión (sugerencias `614c6ae`, índice de host `cc99301`, backfill acotado
`042839d`) y el trabajo de Phantom, Fortress, OpenCode y Verde. Lo que falta de
LIMITLESS son cinco commits: forma de sesión + salto de `SaveSession`, avisos
coalescidos del worker, equivalencia de sugerencias, codificación directa de
listas y documentación.

Para que Codex no tenga que rebasar a mano, la rama
`integration/limitless-supremacy` fusiona ATLAS con esos commits:

- Conflictos: solo dos documentos (se conservaron los de LIMITLESS), `privacy.rs`
  (se conservó el backfill paginado por claves de ATLAS, que acota memoria, más
  las pruebas nuevas), `storage.rs` y `storage_ffi.rs` (prueba de equivalencia y
  ruta directa). `cef_host.cpp` se fusionó sin conflicto.
- Verificado en el árbol fusionado: 80 pruebas Rust, contrato FFI de 32
  operaciones, contrato del panel de privacidad y compilación Zig de
  `cef_host.cpp`.
- Nada de ATLAS se ha reescrito: la rama es una propuesta, no un reemplazo, y
  `mission-068/atlas-nemesis` sigue intacta.

Antes de fusionarla, en Windows: `cargo fmt --check && cargo test --locked`,
`tests/ffi_operations_test.py`, `tests/privacy_panel_contract_test.py`, CTest y
la medición del arnés `tests/bench/windows_cpu.ps1`.

### Estado de ramas (M0070)

Un `cloud_git push` de la rama de trabajo con la cabeza ya fusionada dejó
`mission-067/limitless-singularity` apuntando a este mismo árbol (incluye el
merge de ATLAS). No se ha reescrito el remoto. Para revisar solo el delta de
LIMITLESS existe `mission-067/limitless-only`, que contiene únicamente esos
commits sobre `fea149f`; la propuesta completa sigue siendo esta rama.
