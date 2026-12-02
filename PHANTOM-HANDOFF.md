# PHANTOM HANDOFF — M0048

## Estado actual

- Rama `mission-048/phantom-singularity` desde `mission-042/atlas-overdrive` (`02e1836`).
- Build verificado en `Desktop\NORT-Builds\M0026-Phantom\build\package`.
- ctest 5/5, Rust 49/49, arranque OK.

## Hashes

- NORT.exe `28F2B317CBBF64CCF4F6C4642C8FD0FA89EDE844910AAD46971738FB21F12D31`
- NORT.dll `193CC11EA58F3CDE25DDF633C780F6518D5EA38F29B81ED215CE78218AB01E76`

## Optimizaciones integradas

1. `known_own` (cache PIDs) — CPU minimizado 0,41–0,43% → 0,0–0,33%.
2. Backoff observador 15 s→30 s al minimizar/ocultar.

## Siguiente tarea

BLOQUE A — Baseline Lab: ampliar `tests/` con CPU por hilo, handles,
despertares/s y percentiles; registrar en PHANTOM-SINGULARITY-BENCHMARKS.md.

## Comandos de compilación

```
build.ps1 -BuildRoot <dir> -RustupHome C:\Users\Admin\.rustup -CargoHome C:\Users\Admin\.cargo
ctest --test-dir <build> -C Release
cargo test --release --target x86_64-pc-windows-msvc   (en policy/)
```

## Coordinación

- Verde: `mission-044/project-leviathan` (UI/Horizon) — no tocar.
- Agente 2: Chromium/SQLite. Spectre: Rust/Shield.
- Integrador temporal: Agente 4 (acceso directo NORT Browser.lnk).