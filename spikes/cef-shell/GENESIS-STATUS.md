# M0071 · GENESIS · estado

Rama: `mission-071/project-genesis` · base: `mission-068/atlas-nemesis` (d93c791, el
checkpoint integrado más reciente que existe en el remoto y que contiene
`mission-058/project-rebirth`). `mission-075/final-strike-integration` **no existe** en el
remoto; `integration/limitless-supremacy` y `mission-067/*` sí, y están contenidos en 068.

Worktree: `C:\Users\Admin\Desktop\nort\worktrees\genesis`. Build: `C:\Users\Admin\Desktop\nort\build\genesis-candidate`.

## BLOQUE 01 · Reconocimiento (hecho)

| Componente | Estado real |
| --- | --- |
| Shell nativo | `native_shell.cpp/h`: ventana Win32, pestañas (TabCtrl propio), barra, sugerencias, hook `WH_GETMESSAGE` para atajos. |
| CefHost | `cef_host.cpp` (2.350 líneas): cliente CEF completo, propietario de pestañas, sesión, permisos, descargas, Feather. |
| TabManager | `tab_manager.cpp/h`: modelo único de pestañas (pin, grupos, workspaces, cerradas, undo). No hay segundo modelo. |
| BrowserCommands | `native_shell.h`: interfaz shell → CefHost. Única autoridad de comandos. |
| Eventos / atajos | `OnPreKeyEvent` (CEF) + `MessageHook` + `PostShortcut` → `kShortcutMessage`. |
| Menús | Menú principal Liquid (`main_menu.cpp`), menú de pestaña nativo (`ShowTabMenu`), menús propios de paneles. **No había menú contextual de página.** |
| Navegación | `Navigate`/`OpenExternal` con validación de esquema, host y credenciales. |
| Popups | `OnBeforePopup` solo en runtime Chrome y con gesto de usuario; `OnOpenURLFromTab` mapea disposiciones. |
| Puente Rust/C++ | `nort_navigation_input_valid`, `nort_omnibox_resolve`, `nort_feather_*`, política de persistencia. |
| Build | CMake + MSVC 2022 + CEF 156.0.32 (caché compartida) + Rust MSVC estático. |
| Pruebas | `tests/*`: page_commands, tab_manager, host_key, permission_policy, menu_layout, smoke.ps1, sentinel. |

## BLOQUE 03 · Context menu de enlaces (implementado)

`CefContextMenuHandler` sobre CefHost. `OnBeforeContextMenu` decide filas; `RunContextMenu`
muestra un **único** `TrackPopupMenu` nativo que bombea CEF con un timer de 16 ms mientras
está abierto; `OnContextMenuDismissed` limpia el estado.

Filas (solo las honestas):

- Abrir enlace (lo hace Chromium; no se intercepta).
- Abrir enlace en pestaña nueva (fondo) · Abrir enlace en pestaña en primer plano.
- Copiar dirección del enlace.
- Guardar enlace como… (solo runtime Chrome, donde existe `StartDownload`; gris en Alloy).
- Imagen: abrir en pestaña, copiar dirección, guardar.
- Texto: Copiar; página: Copiar dirección.

Restricciones respetadas: campos editables conservan el menú de Chromium (ortografía, pegar
con estilo); `javascript:`, `file:`, `data:`, `chrome:`, URLs con credenciales y `nort.invalid`
nunca se reabren desde el shell.

## BLOQUE 04 · Link interaction (implementado, pendiente de prueba en navegador)

`nort::links::ResolveClick`: Ctrl → pestaña de fondo, Ctrl+Shift → pestaña en primer plano,
Shift → pestaña nueva activa (ventana propia llegará con multiwindow), Alt → sin cambios.
Si la página ya abrió el enlace (`page_handled`) no se abre una segunda pestaña.

## BLOQUE 06 · Pestañas (parcial)

`TabManager::DropAnchor` resuelve la posición de arrastre a un ancla dentro del bloque
fijado/no fijado, para que el shell no reproduzca las reglas de pin. El arrastre físico de
pestañas en la tira nativa aún no está conectado (siguiente bloque).

## BLOQUE 11 · Pruebas

- `link_menu_test` — pasa.
- `tab_manager_test` (con `DropAnchor`) — pasa.
- `genesis_interaction_probe.py` + `tests/fixtures/links.html` — listos para medir CPU de
  interacción con perfiles sintéticos.

## Pendiente

- Compilación completa de `NORT.dll` con el nuevo handler (en curso).
- Arrastre de pestañas, arrastre de enlaces, popups, atajos que falten, medición antes/después.
