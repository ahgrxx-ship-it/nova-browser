# M0027 FORTRESS — Estado

- Base: `mission-021-024/project-ascension` (84e2650)
- Rama: `mission-027/fortress-stability`
- Directorio: `Desktop/NORT-Fortress` (worktree)
- Fecha: 2026-12-02

## Entorno real (evidencia)

- Rust 1.100.0 / cargo 1.100.0 (`~/.cargo/bin`), target `x86_64-pc-windows-msvc`.
- MSVC 14.44 (VS 2022 Build Tools) + vcvars64 verificados.
- `cmake` y `cl` NO están en PATH; CEF no está presente (`CEF_ROOT` vacío).
  El build completo del shell C++ (`build.ps1`) queda BLOQUEADO por falta de
  CMake/CEF. No se instala software global sin permiso.
- `cargo audit` sobre `spikes/cef-shell/policy/Cargo.lock`: 31 dependencias,
  0 vulnerabilidades (exit 0).

## Hecho (bloque recuperado de Ascension: integridad SQLite)

`Store::open` ahora aplica endurecimiento de integridad y recuperación segura:

- `PRAGMA journal_mode=WAL` — transacciones confirmadas durables ante cierre
  inesperado (el worker es el único dueño de la conexión, `NO_MUTEX` sigue válido).
- `PRAGMA synchronous=FULL` — fsync real por confirmación.
- `PRAGMA foreign_keys=ON`.
- `PRAGMA quick_check` como compuerta: un perfil dañado se rechaza en vez de
  servir filas corruptas.

### Pruebas de regresión añadidas (storage.rs)

- `open_enables_crash_safe_journaling_and_strict_integrity` (WAL/FULL/FK).
- `committed_visits_survive_repeated_reopen_cycles` (50 ciclos apertura/cierre).
- `corrupt_profile_is_rejected_not_served` (perfil corrupto → error).

## Verificación

- `cargo fmt --check`: OK.
- `cargo test --locked` (msvc): **45 passed; 0 failed** (antes 42).
- Build release estático: `nort_spike_policy.lib` (11.274.038 bytes).

## Entrega

- Ruta: `C:\Users\Admin\Desktop\NORT-Builds\M0027-Fortress\nort_spike_policy.lib`
- SHA256: `958940CB19E3C03D2850C7939647DC4C1AB5F95A9F5777BC50001D2A5A8FC580`

## Pendiente / bloqueado (real)

- Reapertura de perfiles persistentes y restauración multipestaña: carrera en
  `native_shell.cpp` (RestoreSession/RestoreIdle) documentada en KNOWN-ISSUES;
  requiere build CEF para reproducir y validar. No se toca sin evidencia.
- CI de Windows y pruebas intermitentes: dependen del runner CEF.
- Auditoría C++/FFI completa, sandbox/TLS/aislamiento de sitios, permisos y
  descargas: requieren el binario CEF.
- No se modifican diseño, motor multimedia ni políticas de rendimiento.
- No se accede a cookies, contraseñas ni perfiles personales (solo sintéticos).