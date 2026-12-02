# ZERO IDLE — Handoff M0051

## Estado

- Rama `mission-051/phantom-zero-idle` (`03b2d0c`).
- Build: `Desktop\NORT-Builds\M0026-Phantom\build\package`.
- ctest 5/5, Rust 49/49. CPU minimizado 0,19–0,26%.

## Optimizaciones CPU (acumuladas Phantom)

1. `known_own` (cache PIDs).
2. Backoff observador 15 s→30 s minimizado.
3. Snapshot caching cada 4 ticks (‑75% enumeración).

## Comandos

```
build.ps1 -BuildRoot <dir> -RustupHome C:\Users\Admin\.rustup -CargoHome C:\Users\Admin\.cargo
ctest --test-dir <build> -C Release
cargo test --release --target x86_64-pc-windows-msvc  (policy/)
python tests\minimized_measure.py --exe <NORT.exe> --profile <prepared> --output <json> --seconds 12
```

## Siguiente tarea

FASE A/B: CPU por hilo con ETW/WPR; ranking de consumidores; medir Home
estabilizado 60 s/5 min. El residual es CEF/Chromium (Agente 2).

## Coordinación

- Verde: PROJECT UNITY/LEVIATHAN (UI) — no tocar.
- Agente 2: consumo activo/navegación/multimedia.
- Integrador temporal: Agente 4 (acceso directo).