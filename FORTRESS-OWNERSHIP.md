# FORTRESS — Ownership

## Agente 2 (yo) — autorizado
- `policy/src/maintenance.rs` (nuevo)
- `policy/src/privacy.rs`, `policy/src/recovery.rs` (creados por mí)
- `policy/src/storage.rs` (solo migración/índices/tests; coordinar cambios de esquema)
- `policy/src/lib.rs` (registro de módulos)
- Docs FORTRESS-*/CHROMIUM-NEXUS-*

## Compartidos — NO editar sin acuerdo
- `policy/src/storage_ffi.rs` (Verde)
- `src/cef_host.cpp`, `src/native_shell.cpp` (Verde/Agente 4)
- `CMakeLists.txt` (Agente 4/Verde)

## Otros agentes
- Verde: Home, sidebar, menús, Liquid, TabManager, Horizon, Command Center, grupos, espacios.
- Agente 4: scheduler, políticas globales de rendimiento, Feather/GameSense.
- Spectre: NORT Shield (no duplicar bloqueador).
- Fantasmita 2: Rust/NORT Shield.

## Regla
Cambios en archivos compartidos → parche delimitado + aviso por GitHub. No sobrescribir.