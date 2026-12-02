# ZERO ACTIVE — Handoff

## Checkpoint
- Rama `mission-052/fortress-zero-active` (base `291dac9`)
- Commit: (ver abajo) · Build previo: `NORT-Builds/M0027-Fortress/build/package`
- SHA256 NORT.dll `079EA9DEBFE10B63D8B8AAEB7D066B87483335A901D24599E7E2D3ACB5E166CD`

## Cambios
- `active_cpu_bench.rs` (fachada pública) + `examples/active_cpu_bench.rs`.
- `Cargo.toml`: crate-type `["staticlib","lib"]`.
- Docs ZERO-ACTIVE-*.

## Pruebas
- Rust 58/58 · fmt OK. (Sin cambios C++; CTest 5/5 previo).

## Reproducir bench
```
cargo run --locked --release --manifest-path spikes/cef-shell/policy/Cargo.toml --target x86_64-pc-windows-msvc --example active_cpu_bench -- 2000
```

## Próxima tarea
1. Optimizar `suggest` (mayor coste evitable) sin perder resultados.
2. Revisar `visit`/fsync con Fortress (no bajar durabilidad).
3. Trazas Chromium por hilo.

## Entrega a Verde (PROJECT UNITY)
Cada mejora incluirá commit, problema, solución, archivos, CPU antes/después, pruebas y límites.