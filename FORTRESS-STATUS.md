# M0027 FORTRESS — Estado

- Base común: `mission-028/atlas` (fusionada en la rama)
- Rama: `mission-027/fortress-stability`
- Directorio: `Desktop/NORT-Fortress` (worktree)
- Fecha: 2026-12-02

## Entorno real (evidencia)

- Rust 1.100.0 / cargo 1.100.0 (`~/.cargo/bin`), target `x86_64-pc-windows-msvc`.
- MSVC 14.44 (VS 2022 Build Tools) + vcvars64 verificados.
- CMake 3.31.6 (VS Build Tools) y CEF `156.0.32+g3d1f4ab` reutilizados desde
  `NORT-Builds/M0026-Phantom` (dependencia, no directorio de compilación).
- Build dir nuevo: `NORT-Builds/M0027-Fortress/build` (no se reutilizan builds ajenos).

## Compilación completa (P0)

- `cmake --build ... --config Release`: **NORT.exe (4.367.360 B)**,
  `NORT-Connected.exe`, `nort-profile-cleaner.exe` generados en `build/package`.
- CTest: **5/5** (page_commands, temporary_profile, tab_manager,
  credential_vault, package_members).

## Reproducciones (P0)

- `smoke.ps1 -Persistent -Cycles 2`: ciclo 1 OK (HTTPS, favoritos, restauración
  de sesión, pestañas, cierre, limpieza); **ciclo 2 falló**: NORT salió (código 0)
  antes de completar → raza de reapertura de perfil persistente (KNOWN-ISSUES).
- `smoke.ps1 -Persistent -Connected`: **falló** "Tab count did not reach 2" →
  fallo de Connected al abrir/cerrar pestaña (Atlas: "falla cerrando una pestaña").

## Medición WAL/FULL y quick_check (P0)

`policy/examples/integrity_bench.rs` (datos sintéticos, 200 commits IMMEDIATE):

| modo | commit | quick_check | check/commit |
|---|---|---|---|
| default (delete/FULL) | 1.348 s | 346 µs | 0.03% |
| wal-full | 345 ms | 109 µs | 0.03% |
| wal-normal | 8.4 ms | 108 µs | 1.28% |

- WAL+FULL es ~3.9x más rápido que el journal por defecto (menos fsync),
  manteniendo durabilidad FULL.
- `quick_check` cuesta ~0.1 ms por apertura (<0.05% del coste de commits): guard
  de integridad prácticamente gratuito.

## Verificación

- `cargo fmt --check`: OK.
- `cargo test --locked` (msvc): **48 passed; 0 failed** (45 + 3 de Atlas).
- `cargo audit` policy: 0 vulnerabilidades.

## Entrega

- Paquete: `C:\Users\Admin\Desktop\NORT-Builds\M0027-Fortress\build\package`
- SHA256 de artefactos en `NORT-Builds/M0027-Fortress/SHA256SUMS.txt`.

## Pendiente / bloqueado (real)

- Corrección de la raza de reapertura (ciclo 2) y del cierre Connected: requieren
  instrumentación CEF; se coordina con Codex. No se toca sin evidencia.
- Sandbox/TLS/aislamiento/permisos y Privacy Center: requieren el binario CEF ya
  compilado; siguiente fase.
- No se modifican diseño, motor multimedia ni políticas de rendimiento.
- Solo perfiles sintéticos; sin acceso a datos personales.