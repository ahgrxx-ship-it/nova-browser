# PHANTOM OWNERSHIP — M0048

## Módulos asignados a Agente 4 (rendimiento)

- `spikes/cef-shell/src/feather_engine.cpp` — observador Feather (CPU/RAM).
- `spikes/cef-shell/policy/src/feather.rs` — políticas de muestreo/pressure.
- `spikes/cef-shell/policy/src/scheduler.rs` — scheduler (concurrencia).
- `spikes/cef-shell/tests/{idle,startup,minimized}_measure.py` — arnés perf.
- `spikes/cef-shell/CMakeLists.txt` y `policy/Cargo.toml` — flags de compilación.

## Componentes reservados de Verde (NO modificar)

- Home, Wallpaper, Sidebar, Menú principal, Menús contextuales.
- Diseño, Botones, Liquid Signature.
- TabManager y funcionalidades Horizon, Grupos/espacios, Command Center.

## Fronteras compartidas (coordinar antes de editar)

- `cef_host.cpp`, `native_shell.cpp`, `storage_ffi.rs`, `CMakeLists.txt`.
- Verificar diff de ramas activas (Verde `mission-044/project-leviathan`,
  Agente 2, Spectre) antes de tocar.

## Regla

Medir el coste de funciones de Verde sin reescribirlas. Publicar parches
independientes para que Verde los incorpore.