# UNITY — arquitectura única

## Decisión

Un solo navegador: shell Win32 + CEF Alloy, con un único `TabManager` C++ y un
único worker Rust de persistencia. No se crea otro scaffold, otro modelo de
pestañas ni una segunda política de recursos.

## Capas

```
Win32 NativeShell (chrome, menú, Home host)
        │ BrowserCommands
CefHost (CEF handlers, pestañas, Feather UI, Library)
        │                         │
TabManager (C++, UI thread)       BrowserData (FFI)
                                  │
                        north-spike-policy (Rust, worker dedicado)
                        storage · sessions · privacy · recovery
                        maintenance · downloads · migration · feather
                                  │
                               SQLite WAL/FULL + quick_check
```

- **UI thread**: solo estado de pestañas, ventanas y comandos. Ninguna consulta
  SQLite bloquea el hilo.
- **Worker Rust**: dueño exclusivo de la conexión; peticiones con serial,
  prioridad y respuestas por callback. Handles son tokens no reutilizados y
  ligados al hilo propietario.
- **CEF**: un navegador por pestaña materializada; las pendientes no tienen
  renderer. Sandbox y Site Isolation permanecen activos.
- **Home**: recurso del scheme `https://nort.invalid/` servido por
  `StartPageFactory`; CSP sin red salvo el formulario de búsqueda.

## Autoridades

| Dato | Autoridad única |
|---|---|
| Pestañas, grupos, espacios, selección, undo | `TabManager` |
| Sesión persistida | `sessions.rs` (64 pestañas, validación) |
| Favoritos/historial/sugerencias | `storage.rs` + `BrowserData` |
| Preferencias de inicio/descargas/Feather | `storage`/diálogos existentes |
| Permisos y datos por sitio | `privacy.rs` (backend listo, sin UI) |
| Copias y recuperación | `recovery.rs` (backend listo, sin UI) |
| Mantenimiento SQLite | `maintenance.rs` (backend listo, sin FFI) |

## Fronteras que no se cruzan

- C++ no interpreta JSON de permisos: usa operaciones FFI tipadas.
- Rust no crea ni destruye navegadores CEF.
- El menú solo muestra acciones con handler real; una sección nueva exige
  backend y consumidor.
- La sidebar eliminada está prohibida por `tests/no_sidebar.cmake`.

## Deuda arquitectónica conocida

1. `privacy`, `recovery` y `maintenance` necesitan operaciones en
   `browser_data.{h,cpp}` y una pantalla; hasta entonces son backend sin
   producto.
2. La tira de pestañas usa índices de `TabCtrl`; plegar grupos exige migrarla a
   identificadores.
3. El zoom se aplica por navegador pero no se persiste por sitio.
4. Feather y GameSense comparten el observador; no debe añadirse otro.
5. El cache de PIDs propios de Phantom debe pasar a `(pid, creation_time)`.
