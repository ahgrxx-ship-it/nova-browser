# stability-lab — fugas y UB/carreras verificados (Bloque I-2)

Dos mecanismos para la misma pregunta (¿el código real fuga o tiene
UB?), en dos entornos:

1. **Nativo** — `#[global_allocator]` contador: los ciclos de trabajo
   reales (omnibox, pestañas/política, filas de página) deben volver
   **exactamente** al baseline de `live_bytes`.
2. **Miri** (nightly) — los mismos ciclos interpretados + su detector de
   fugas, más **3 demos `#[ignore]`** con defectos intencionados
   (carrera, OOB, fuga) que *deben* fallar: si no fallaran, la corrida
   limpia no probaría nada.

Informe: [`docs/corex/stability-lab.md`](../../../docs/corex/stability-lab.md).
Evidencia: `docs/corex/evidence/stability-lab-report.json` y
`docs/corex/evidence/stability-miri-report.json`.

## Uso

```powershell
# Nativo: tests (8) + runner con evidencia
cargo test --locked --manifest-path experiments/corex/stability-lab/Cargo.toml
cargo run --release --locked --manifest-path experiments/corex/stability-lab/Cargo.toml `
  --bin stability-runner -- --json docs/corex/evidence/stability-lab-report.json

# Miri (requiere nightly + miri: rustup toolchain install nightly --profile minimal --component miri)
cargo +nightly miri setup
cargo +nightly miri test --locked --manifest-path experiments/corex/stability-lab/Cargo.toml
# Los demos DEBEN fallar (exit 1). Uno por uno: Miri aborta en la primera detección.
cargo +nightly miri test --locked --manifest-path experiments/corex/stability-lab/Cargo.toml `
  -- --ignored miri_detects_data_race
```

## Notas

- **Toolchain**: el repo fija `1.100.1` (stable); Miri necesita
  `+nightly` explícito (no cambiar `rust-toolchain.toml`).
- Los tests que miden toman `MEASURE_LOCK` (contadores globales +
  `cargo test` en paralelo).
- Bajo Miri el allocator contador se desactiva (`cfg(not(miri))`): la
  verificación de fugas la hace el detector de Miri al salir.
- Los tests con sleeps/deadlines del Concurrency Lab **no** son aptos
  para Miri (no soporta esperas reales): no se ejecutan aquí.
