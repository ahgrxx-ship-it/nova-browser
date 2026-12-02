# stress-engine — carga sostenida sobre código real de NORT (Bloque I)

Cuatro escenarios (omnibox, pestañas/política, churn de allocs, churn de
hilos) durante N segundos, con monitor de salud del proceso (working
set, bytes privados, handles) y veredicto con umbrales testeados.

Informe: [`docs/corex/stress-engine.md`](../../docs/corex/stress-engine.md).
Evidencia: [`docs/corex/evidence/stress-engine-report.json`](../../docs/corex/evidence/stress-engine-report.json).

## Uso

```powershell
cargo run --release --locked --manifest-path tools/stress-engine/Cargo.toml `
  -- --duration-sec 15 --threads 4 --window-ms 500 `
  --json docs/corex/evidence/stress-engine-report.json

# Un solo escenario
... --scenario thread-churn --duration-sec 30
```

Escenarios: `all` (default), `omnibox-flood`, `tabs-policy`,
`alloc-churn`, `thread-churn`.

## Salida

- Por escenario: throughput, ok/err, working set (Δ + pendiente),
  handles (Δ), degradación de la última ventana vs la primera mitad y
  **veredicto** (`pass` / `suspect` / `fail`).
- `fail` → código de salida 1 (listo para CI si algún día se quiere
  gate; por defecto el CI estable solo corre fmt/check/test).
- JSON con las ventanas crudas por escenario.

## Umbrales del veredicto (testeados en `analysis.rs`)

| nivel | condiciones |
|-------|-------------|
| `fail` | degradación > 50 %, o handles +2000 |
| `suspect` | degradación > 20 %, handles +500, o working set +16 MiB con pendiente > 512 KiB/s (solo si el escenario no espera crecimiento de heap) |
| `pass` | todo lo demás |

`alloc-churn` espera crecimiento de heap (el allocator no devuelve
memoria al SO): su working set se reporta pero no se flaggea — la
detección precisa de fugas es de `experiments/corex/stability-lab/`.

## Nota de método

Las unidades de `ops` difieren por escenario (1 resolve, 1 decisión de
pestaña, 1 lote de filas, 1 spawn/join): compara siempre el mismo
escenario entre corridas, nunca entre escenarios. Y revisa las ventanas
crudas del JSON antes de creer un porcentaje: 0 % de degradación con
30 ventanas planas es fuerte, un % con 4 ventanas no.
