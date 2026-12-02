# M0024 · D19 — Auditoría del sistema de ventanas (native_shell.cpp)

Fecha: 2026-12-02 · rama `mission-021-024/project-ascension`
Fuentes: `spikes/cef-shell/src/native_shell.cpp` (merge 018+014), `native_shell.h`.

## 1. Mapa de mensajes relevante

| Mensaje | Dónde | Comportamiento actual |
|---------|-------|----------------------|
| `WM_NCCREATE` | `WindowProc` | guarda `GWLP_USERDATA` |
| `WM_SIZE` | `HandleMessage` | `Layout()` + `LayoutSidebar()`; **return 0** (sin `DefWindowProc`) |
| `WM_MOVE` / `WM_WINDOWPOSCHANGED` | `HandleMessage` | `UpdateVeil` + `LayoutSidebar()`; **return 0 sin `DefWindowProc`** |
| `WM_GETMINMAXINFO` | `HandleMessage` | `ptMinTrackSize = {Px(424), Px(265)}`; return 0 |
| `WM_DPICHANGED` | — | **no procesado** (ver §3) |
| `WM_WINDOWPOSCHANGED` (sidebar) | `SidebarProc` | `shell->LayoutSidebar()` antes de `DefSubclassProc` |
| `WM_SIZE` (sidebar) | `SidebarProc` | `InvalidateRect` |

## 2. Hipótesis de la misión verificada en código (NO aún en runtime)

**Bucle de reentrada sidebar (coincide con la hipótesis `WM_WINDOWPOSCHANGED →
LayoutSidebar → SetWindowPos`):**

1. `HandleMessage(WM_WINDOWPOSCHANGED)` → `LayoutSidebar()` →
   `SetWindowPos(sidebar_, …)` (línea 476).
2. Ese `SetWindowPos` dispara `WM_WINDOWPOSCHANGED` **en la sidebar** →
   `SidebarProc` línea 867-870 → `shell->LayoutSidebar()` → `SetWindowPos`
   otra vez.
3. `LayoutSidebar` no compara la geometría pedida con la actual: recalcula y
   llama `SetWindowPos` incondicionalmente con `SWP_SHOWWINDOW`.

Mientras la posición calculada no cambie, `SetWindowPos` con la misma
geometría no genera ciclo (Windows lo detecta), pero **durante un
redimensionado/arrastre** cada cambio reentra en el bucle con
`SWP_SHOWWINDOW` forzado (puede re-mostrar la sidebar y pisar el estado).

**Corrección planeada (D21, con prueba):**
- `SidebarProc(WM_WINDOWPOSCHANGED)`: no llamar `LayoutSidebar()` si la
  geometría actual ya coincide con la calculada (comparar rect), o bien
  eliminar la llamada y dejar que solo la ventana principal orqueste.
- `LayoutSidebar`: usar `SWP_NOACTIVATE | SWP_NOOWNERZORDER` y quitar
  `SWP_SHOWWINDOW` del camino de reentrada (el show se hace en
  `SetSidebarVisible`).
- Reentrada: flag `layout_sidebar_guard_` (RAII) para romper cualquier
  bucle residual.

## 3. Hallazgos adicionales (auditoría)

1. **`WM_WINDOWPOSCHANGED` devuelve 0 sin `DefWindowProcW`** en
   `HandleMessage` (líneas 1324-1327). `DefWindowProc` para este mensaje
   sintetiza el procesamiento por defecto de `WM_SIZE`/`WM_MOVE`; aquí se
   devuelven como casos propios, pero **sin pasar por DefWindowProc se
   pierde todo el default processing** (p. ej. actualización de región de
   ventana). Se verificará en runtime con un `WM_WINDOWPOSCHANGED` de
   redimensionado real; si hay diferencia, pasar a
   `DefWindowProcW(window, message, …)` al final de los cases `WM_SIZE`/
   `WM_MOVE`/`WM_WINDOWPOSCHANGED` respetando el contrato MSDN.
2. **`WM_DPICHANGED` no está procesado**: en DPI por monitor, Windows
   envía `WM_DPICHANGED` con el rect sugerido; sin manejarlo la ventana
   cambia de escala solo al redimensionar. M0022/B9 lo exige. Plan:
   manejar `WM_DPICHANGED`, recomputar `dpi_`, aplicar el rect sugerido y
   re-layout completo.
3. **No hay F11 / pantalla completa** en el shell (enum `Shortcut` solo
   tiene `kOpen, kClose, kNext, kPrevious, kLocation, kShowDownloads`; no
   hay caso `VK_F11` ni estilo `WS_POPUP` a monitor completo). D20 debe
   implementarlo: `WM_SIZE` → rect del monitor (`MonitorFromWindow` +
   `GetMonitorInfo`), ocultar sidebar/toolbar según diseño, restaurar
   geometría guardada, sin huecos (evitar bordes: quitar `WS_CAPTION`/
   `WS_THICKFRAME` o usar rect de monitor con `SWP_FRAMECHANGED`).
4. **Sidebar de altura completa** (`h = client.bottom - y`, línea 475):
   D21 la convertirá en "burbuja compacta" conservando la dirección visual
   de Kilo (mismos colores/iconos, alto acotado).
5. `WM_GETMINMAXINFO` no contempla maximización en monitors con área de
   trabajo distinta (taskbar multi-monitor) — revisar en D20 (max/restaurar
   sin cubrir la taskbar del monitor secundario).
6. `SidebarProc` procesa `WM_MOUSEMOVE/LEAVE/SETFOCUS/KILLFOCUS` con
   `InvalidateRect` sin `BeginPaint` — correcto (invalida, no pinta), sin
   riesgo.

## 4. Plan de verificación (sin asumir)

- Reproducir la regresión visual de Kilo con el ejecutable real
  (capturas) antes de tocar código → D18.
- Tras cada fix: captura del mismo escenario antes/después.
- Prueba de estrés de reentrada: 100 × redimensionar/restaurar mientras la
  sidebar está visible (D24), comprobando que no hay ciclos (muestreo de
  CPU de NORT durante el ciclo ≈ 0 tras estabilizar).
