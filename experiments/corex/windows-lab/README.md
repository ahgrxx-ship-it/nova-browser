# windows-lab — timers y QoS de Windows medidos (Bloque H)

Dos experimentos con las APIs reales de Windows:

- **H1 · timers** — latencia real de `Sleep` vs waitable timers con y sin
  `CREATE_WAITABLE_TIMER_HIGH_RESOLUTION`, para 1/2/5/10/15 ms, 30
  muestras por celda con mediana/p95/jitter/CV y % de excesos.
- **H2 · QoS** — throughput de un bucle de CPU con EcoQoS (power
  throttling), `THREAD_PRIORITY_IDLE` y `THREAD_PRIORITY_BELOW_NORMAL`,
  en **rondas intercaladas** con dos controles `normal` para medir la
  deriva de la sesión.

Informe: [`docs/corex/windows-lab.md`](../../../docs/corex/windows-lab.md).
Evidencia: [`docs/corex/evidence/windows-lab-report.json`](../../../docs/corex/evidence/windows-lab-report.json).

## Uso

```powershell
cargo run --release --locked --manifest-path experiments/corex/windows-lab/Cargo.toml `
  -- --json docs/corex/evidence/windows-lab-report.json

# Corrida rápida (menos muestras)
... -- --quick --json -
```

Opciones: `--timer-reps N` (30), `--qos-reps N` (5), `--qos-target-ms N`
(250), `--quick`, `--json PATH` (si se omite, el JSON va a stdout).

## Notas

- **Toolchain**: el repo fija GNU en `rust-toolchain.toml`, pero este
  crate necesita el target MSVC (`windows-sys`): usa
  `cargo +1.100.1-x86_64-pc-windows-msvc ...` o verifica que
  `rustup show active-toolchain` apunte a `*-pc-windows-msvc`.
- El `QosGuard` (RAII) restaura prioridad y EcoQoS siempre, también si
  un test panickea.
- Si el SO no soporta el flag de alta resolución o EcoQoS, la celda
  aparece como `NO DISPONIBLE` / `NO APLICADO` con el error — nunca como
  ceros inventados.
- Revisa el **control de deriva** antes de creerte un porcentaje: si
  supera ±5 %, la corrida no es interpretable.
